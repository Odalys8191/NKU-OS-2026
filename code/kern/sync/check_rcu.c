#ifdef P10_RCU
#include <rcu.h>
#include <proc.h>
#include <kmalloc.h>
#include <sync.h>
#include <error.h>
#include <stdio.h>

#define ROUNDS 16
#define LAST (3 + ROUNDS + 2)

struct sample {
    unsigned version, value, inverse;
};

static struct rcu_domain domain;
static struct {
    uintptr_t address;
    unsigned frees;
} audit[LAST + 1];
static unsigned allocated, freed;
static bool fail_next;

static unsigned
payload(unsigned version) {
    return 17 * version + 31;
}

static struct sample *
prepare(unsigned version) {
    // Test-only failure injection at the private allocation boundary.
    struct sample *s = fail_next ? NULL : kmalloc(sizeof(*s));
    fail_next = 0;
    if (s == NULL)
        return NULL;
    assert(version == allocated + 1 && version <= LAST);
    s->version = version;
    s->value = payload(version);
    s->inverse = ~s->value;
    audit[version].address = (uintptr_t)s;
    allocated++;
    cprintf("[RCU] alloc v%u at %p\n", version, s);
    return s;
}

static int
publish(unsigned version) {
    struct sample *s = prepare(version);
    if (s == NULL)
        return -E_NO_MEM;
    rcu_publish(&domain, s);
    cprintf("[RCU] T%d published v%u old_readers=%u\n", current->pid, version,
            domain.readers[domain.active ^ 1]);
    return 0;
}

static void
verify(const struct sample *s, unsigned version) {
    assert(version > 0 && version <= allocated);
    assert((uintptr_t)s == audit[version].address && audit[version].frees == 0);
    assert(s->version == version && s->value == payload(version));
    assert(s->inverse == ~s->value);
}

// This test publishes consecutive versions. Check identity before touching
// the object, and count only a completed kfree, never a retirement request.
static void
dispose(void *ptr) {
    unsigned v = freed + 1;
    assert((read_csr(sstatus) & SSTATUS_SIE) && domain.readers[domain.active ^ 1] == 0);
    assert(ptr != domain.published);
    verify(ptr, v);
    kfree(ptr);
    audit[v].frees++;
    freed++;
    cprintf("[RCU] kfree v%u at %p count=%u\n", v,
            (void *)audit[v].address, audit[v].frees);
}

static void
check_idle(void) {
    assert(domain.readers[0] == 0 && domain.readers[1] == 0);
    assert(!domain.writer && !domain.retired && !domain.wait_old);
    assert(domain.drained.value == 0 && wait_queue_empty(&domain.drained.wait_queue));
    assert(domain.writers.value == 1 && wait_queue_empty(&domain.writers.wait_queue));
}

static int
start(int (*fn)(void *), void *arg) {
    int pid = kernel_thread(fn, arg, 0);
    assert(pid > 0);
    return pid;
}

static void
join(int pid) {
    int status;
    assert(do_wait(pid, &status) == 0 && status == 0);
}

static semaphore_t a_holds, published, c_holds, reclaimed;

static int
reader_a(void *arg) {
    struct rcu_read r = {0};
    rcu_read_lock(&domain, &r);
    verify(rcu_dereference(&r), 1);
    cprintf("[RCU] A=T%d holds v1\n", current->pid);
    up(&a_holds);
    down(&c_holds);
    verify(rcu_dereference(&r), 1);
    assert(freed == 0 && domain.readers[0] == 1 && domain.readers[1] == 1);
    wait_t *w = wait_queue_first(&domain.drained.wait_queue);
    assert(w != NULL && w->proc == domain.writer && w->proc->state == PROC_SLEEPING);
    cprintf("[RCU] A rechecked v1 intact, freed=0, B asleep, A unlocks\n");
    rcu_read_unlock(&r);
    assert(r.domain == NULL && r.snapshot == NULL);
    return 0;
}

static int
writer_b(void *arg) {
    down(&a_holds);
    cprintf("[RCU] B=T%d updating\n", current->pid);
    assert(publish(2) == 0);
    up(&published);
    rcu_synchronize(&domain);
    assert(freed == 1 && audit[1].frees == 1 && domain.readers[1] == 1);
    cprintf("[RCU] B reclaimed v1 once while C still holds v2\n");
    up(&reclaimed);
    return 0;
}

static int
reader_c(void *arg) {
    down(&published);
    struct rcu_read r = {0};
    rcu_read_lock(&domain, &r);
    verify(rcu_dereference(&r), 2);
    assert(freed == 0);
    cprintf("[RCU] C=T%d holds v2, freed=0\n", current->pid);
    up(&c_holds);
    down(&reclaimed);
    verify(rcu_dereference(&r), 2);
    assert(freed == 1);
    cprintf("[RCU] C rechecked v2 intact, freed=1\n");
    rcu_read_unlock(&r);
    return 0;
}

// Two real readers of each old version. Release them separately and
// alternate between early up and a writer already blocked in down.
static semaphore_t begin, pinned, leave[2], left[2];

static int
round_reader(void *arg) {
    int id = (int)(uintptr_t)arg;
    struct rcu_read r = {0};
    for (unsigned v = 3; v < 3 + ROUNDS; v++) {
        down(&begin);
        rcu_read_lock(&domain, &r);
        verify(rcu_dereference(&r), v);
        up(&pinned);
        down(&leave[id]);
        verify(rcu_dereference(&r), v);
        assert(freed == v - 1);
        if (id == 1 && (v & 1))
            assert(!wait_queue_empty(&domain.drained.wait_queue));
        rcu_read_unlock(&r);
        up(&left[id]);
    }
    return 0;
}

static void
check_rounds(void) {
    sem_init(&begin, 0);
    sem_init(&pinned, 0);
    for (int i = 0; i < 2; i++) {
        sem_init(&leave[i], 0);
        sem_init(&left[i], 0);
    }
    int first = start(round_reader, NULL);
    int last = start(round_reader, (void *)1);
    for (unsigned v = 3; v < 3 + ROUNDS; v++) {
        up(&begin);
        up(&begin);
        down(&pinned);
        down(&pinned);
        unsigned old = domain.active;
        assert(domain.readers[old] == 2 && publish(v + 1) == 0);
        up(&leave[0]);
        down(&left[0]);
        assert(domain.readers[old] == 1 && domain.drained.value == 0 && freed == v - 1);
        up(&leave[1]);
        if (v & 1) {
            rcu_synchronize(&domain);
            down(&left[1]);
        } else {
            down(&left[1]);
            assert(domain.readers[old] == 0 && domain.drained.value == 1);
            rcu_synchronize(&domain);
        }
        check_idle();
        assert(freed == v && audit[v].frees == 1);
        cprintf("[RCU] round %u %s readers=0/0 credit=0\n",
                v - 2, (v & 1) ? "blocked" : "early");
    }
    join(first);
    join(last);
}

static semaphore_t first_update, second_attempt;

static int
serial_writer(void *arg) {
    unsigned v = (unsigned)(uintptr_t)arg;
    if (v == LAST)
        up(&second_attempt);
    assert(publish(v) == 0);
    if (v == LAST - 1)
        up(&first_update);
    rcu_synchronize(&domain);
    return 0;
}

static void
check_writers(void) {
    struct rcu_read outer = {0}, inner = {0};
    sem_init(&first_update, 0);
    sem_init(&second_attempt, 0);
    rcu_read_lock(&domain, &outer);
    int first = start(serial_writer, (void *)(LAST - 1));
    down(&first_update);
    int second = start(serial_writer, (void *)LAST);
    down(&second_attempt);
    wait_t *w = wait_queue_first(&domain.writers.wait_queue);
    assert(w && w->proc->pid == second && domain.writer->pid == first);
    rcu_read_lock(&domain, &inner);
    verify(rcu_dereference(&inner), LAST - 1);
    verify(rcu_dereference(&outer), LAST - 2);
    cprintf("[RCU] nested v%u/v%u, writer T%d queued behind T%d\n",
            LAST - 2, LAST - 1, second, first);
    rcu_read_unlock(&inner);
    rcu_read_unlock(&outer);
    join(first);
    join(second);
    check_idle();
    assert(freed == LAST - 1);
}

void
check_rcu(void) {
    struct sample *initial = prepare(1);
    assert(initial != NULL);
    rcu_init(&domain, initial, dispose);
    sem_init(&a_holds, 0);
    sem_init(&published, 0);
    sem_init(&c_holds, 0);
    sem_init(&reclaimed, 0);
    int a = start(reader_a, NULL);
    int b = start(writer_b, NULL);
    int c = start(reader_c, NULL);
    join(a);
    join(b);
    join(c);
    check_idle();

    fail_next = 1;
    assert(publish(3) == -E_NO_MEM && allocated == 2 && freed == 1);
    verify(domain.published, 2); // no other threads are using this domain
    check_idle();
    cprintf("[RCU] injected allocation failure kept v2\n");
    assert(publish(3) == 0 && !domain.wait_old);
    rcu_synchronize(&domain);
    assert(freed == 2 && audit[2].frees == 1);
    check_idle();
    cprintf("[RCU] no-reader update reclaimed v2 immediately\n");

    check_rounds();
    check_writers();
    verify(domain.published, LAST);
    rcu_publish(&domain, NULL);
    rcu_synchronize(&domain);
    check_idle();
    assert(!domain.published && allocated == LAST && freed == allocated);
    for (unsigned i = 1; i <= LAST; i++)
        assert(audit[i].frees == 1);
    cprintf("[RCU] PASS rounds=%u allocated=%u freed=%u readers=0/0 live=0\n",
            ROUNDS, allocated, freed);
}
#endif
