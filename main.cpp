#include <iostream>
#include <string>
#include <cstdlib>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>

using namespace std;

int main(int argc, char* argv[]) {
    string policy = "fifo";
    int n = 10;
    bool verbose = false;
    bool quiet = false;
    int i = 1;

    // read the command line options
    while (i < argc && argv[i][0] == '-') {
        string option = argv[i];

        if (option == "-p" && i + 1 < argc) {
            policy = argv[++i];
        } else if (option == "-n" && i + 1 < argc) {
            n = atoi(argv[++i]);
        } else if (option == "-v") {
            verbose = true;
        } else if (option == "-q") {
            quiet = true;
        } else {
            cout << "Invalid option" << endl;
            return 1;
        }

        i++;
    }

    // check the selected policy
    if (policy != "fifo" && policy != "lru" &&
        policy != "clock" && policy != "lfu") {
        cout << "Invalid policy" << endl;
        return 1;
    }

    if (n <= 0) {
        cout << "Invalid page allocation" << endl;
        return 1;
    }

    if (i >= argc) {
        cout << "Missing command" << endl;
        return 1;
    }

    pid_t ch_pid = fork();

    if (ch_pid == 0) {
        // allow the parent to trace the child
        ptrace(PTRACE_TRACEME, 0, nullptr, nullptr);

        // run the command and its arguments
        execvp(argv[i], &argv[i]);
        perror("execvp");
        return 1;
    } else {
        int status;
        user_regs_struct regs;
        long pageSize = sysconf(_SC_PAGESIZE);

        // wait for the child to stop
        waitpid(ch_pid, &status, 0);

        while (WIFSTOPPED(status)) {
            // get the cpu registers
            if (ptrace(PTRACE_GETREGS, ch_pid, nullptr, &regs) == -1)
                break;

            // calculate the virtual page number
            unsigned long address = regs.rip;
            unsigned long page = address / pageSize;

            cout << hex << address << " Page: " << page << endl;

            // move to the next instruction
            if (ptrace(PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr) == -1)
                break;

            if (waitpid(ch_pid, &status, 0) == -1)
                break;
        }
    }

    return 0;
}
