// lab6 Challenge 1 2412266: real user-mode nonpreemption and voluntary yield.
#include <ulib.h>
#include <stdio.h>

int main(void)
{
    int pids[3], status;
    for (int i = 0; i < 3; i++) {
        pids[i] = fork();
        assert(pids[i] >= 0);
        if (pids[i] == 0) {
            cprintf("FIFO start %d\n", i);
            unsigned start = gettime_msec();
            while ((unsigned)gettime_msec() - start < 120)
                asm volatile("" ::: "memory");
            cprintf("FIFO end %d\n", i);
            exit(i);
        }
    }
    for (int i = 0; i < 3; i++)
        assert(waitpid(pids[i], &status) == 0 && status == i);

    for (int i = 0; i < 3; i++) {
        pids[i] = fork();
        assert(pids[i] >= 0);
        if (pids[i] == 0) {
            cprintf("FIFO yield %d\n", i);
            yield();
            cprintf("FIFO resume %d\n", i);
            exit(i);
        }
    }
    for (int i = 0; i < 3; i++)
        assert(waitpid(pids[i], &status) == 0 && status == i);
    cprintf("fifo_test pass.\n");
    return 0;
}
