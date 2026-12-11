// lab6 function3 2412566: real fork -> waitpid block -> child exit -> wakeup.
#include <ulib.h>
#include <stdio.h>
int main(void) {
    lab6_setpriority(1);
    for (int i=0; i<4; i++) yield();
    for (int round=0; round<3; round++) {
        int child = fork(), status;
        assert(child >= 0);
        if (child == 0) {
            lab6_setpriority(1);
            // Parent must enter waitpid before we exit; yield gives it a turn.
            for (int i=0; i<8; i++) yield();
            cprintf("ADMISSION CHILD round=%d pid=%d done\n", round, getpid());
            exit(40+round);
        }
        cprintf("ADMISSION WAIT round=%d parent=%d child=%d\n", round, getpid(), child);
        assert(waitpid(child, &status) == 0 && status == 40+round);
        cprintf("ADMISSION REAP round=%d parent=%d child=%d\n", round, getpid(), child);
    }
    cprintf("stride_admission pass.\n");
    return 0;
}
