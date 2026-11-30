#include <stdio.h>
#include <ulib.h>
static volatile int value = 7;
extern unsigned char _start[];
int main(void) {
    for (int i = 0; i < 32; i++) {
        int pid = fork();
        assert(pid >= 0);
        if (pid == 0) {
            assert(value == 7);
            value = 11;
            int next = fork();
            assert(next >= 0);
            if (next == 0) { assert(value == 11); value = 19; exit(0); }
            int status = -1;
            assert(waitpid(next, &status) == 0 && status == 0);
            assert(value == 11);
            exit(0);
        }
        int status = -1;
        assert(waitpid(pid, &status) == 0 && status == 0);
        assert(value == 7);
    }
    int pid = fork();
    assert(pid >= 0);
    if (pid == 0) { *(volatile unsigned char *)(uintptr_t)_start = 0; exit(0); }
    int status = 0;
    assert(waitpid(pid, &status) == 0 && status != 0);

    cprintf("COW user multigeneration isolation readonly wait-copyout PASS\n");
    return 0;
}


