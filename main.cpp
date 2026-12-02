#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>

using namespace std;

int main() {
    pid_t ch_pid = fork();

    if (ch_pid == 0) {
        // allow the parent to trace the child
        ptrace(PTRACE_TRACEME, 0, nullptr, nullptr);

        // run the assembly program
        char *args[] = {(char *) "./short-loop", nullptr};
        execvp(args[0], args);
        return 1;
    } else {
        int status;
        user_regs_struct regs;

        // wait for the child to stop
        waitpid(ch_pid, &status, 0);

        while (WIFSTOPPED(status)) {
            // get the cpu registers
            if (ptrace(PTRACE_GETREGS, ch_pid, nullptr, &regs) == -1)
                break;

            // print the instruction address
            cout << hex << regs.rip << endl;

            // move to the next instruction
            if (ptrace(PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr) == -1)
                break;

            if (waitpid(ch_pid, &status, 0) == -1)
                break;
        }
    }

    return 0;
}
