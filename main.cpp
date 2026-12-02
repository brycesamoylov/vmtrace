#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <linux/ptrace.h>

using namespace std;

int main() {
    pid_t ch_pid = fork();

    if (ch_pid == 0) {
        // allow the parent to trace the child
        ptrace((__ptrace_request) PTRACE_TRACEME,
               0, nullptr, nullptr);

        raise(SIGSTOP);

        // run ls -l
        char *args[] = {(char *) "ls",
                        (char *) "-l", nullptr};
        execvp(args[0], args);
        return 1;
    } else {
        ptrace_syscall_info sc_info;
        int status;

        // wait for the child to stop
        waitpid(ch_pid, &status, 0);

        ptrace((__ptrace_request) PTRACE_SETOPTIONS,
               ch_pid, nullptr, PTRACE_O_TRACESYSGOOD);

        ptrace((__ptrace_request) PTRACE_SYSCALL,
               ch_pid, nullptr, nullptr);

        while (true) {
            if (waitpid(ch_pid, &status, 0) == -1)
                break;

            if (WIFEXITED(status) || WIFSIGNALED(status))
                break;

            // get system call information
            ptrace((__ptrace_request) PTRACE_GET_SYSCALL_INFO,
                   ch_pid, sizeof(sc_info), &sc_info);

            if (sc_info.op == PTRACE_SYSCALL_INFO_ENTRY) {
                cout << "System call ID: "
                     << sc_info.entry.nr << endl;
            }

            // continue to the next system call
            ptrace((__ptrace_request) PTRACE_SYSCALL,
                   ch_pid, nullptr, nullptr);
        }
    }

    return 0;
}
