#include <iostream>
#include <string>
#include <cstdlib>
#include <vector>
#include <iomanip>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/user.h>

using namespace std;

// first in first out replacement
bool fifo(vector<unsigned long>& pages, unsigned long page, int n) {
    for (unsigned long p : pages) {
        if (p == page)
            return false;
    }

    if (pages.size() == n)
        pages.erase(pages.begin());

    pages.push_back(page);
    return true;
}

// least recently used replacement
bool lru(vector<unsigned long>& pages, unsigned long page, int n) {
    // move an existing page to the end
    for (int i = 0; i < pages.size(); i++) {
        if (pages[i] == page) {
            pages.erase(pages.begin() + i);
            pages.push_back(page);
            return false;
        }
    }

    // remove the least recently used page
    if (pages.size() == n)
        pages.erase(pages.begin());

    pages.push_back(page);
    return true;
}

// clock replacement
bool clockPolicy(vector<unsigned long>& pages, vector<int>& bits,
                 int& hand, unsigned long page, int n) {

    // check if the page is already in memory
    for (int i = 0; i < pages.size(); i++) {
        if (pages[i] == page) {
            bits[i] = 1;
            return false;
        }
    }

    // add the page if there is room
    if (pages.size() < n) {
        pages.push_back(page);
        bits.push_back(1);
        return true;
    }

    // give recently used pages a second chance
    while (bits[hand] == 1) {
        bits[hand] = 0;
        hand = (hand + 1) % n;
    }

    // replace the page and move the hand
    pages[hand] = page;
    bits[hand] = 1;
    hand = (hand + 1) % n;

    return true;
}

// least frequently used replacement
bool lfu(vector<unsigned long>& pages, vector<int>& counts,
         unsigned long page, int n) {

    // increase the count if the page already exists
    for (int i = 0; i < pages.size(); i++) {
        if (pages[i] == page) {
            counts[i]++;
            return false;
        }
    }

    // find the least frequently used page
    if (pages.size() == n) {
        int smallest = 0;

        for (int i = 1; i < counts.size(); i++) {
            if (counts[i] < counts[smallest])
                smallest = i;
        }

        // remove the page and its count
        pages.erase(pages.begin() + smallest);
        counts.erase(counts.begin() + smallest);
    }

    // add the new page with a count of one
    pages.push_back(page);
    counts.push_back(1);

    return true;
}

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

    if (ch_pid < 0) {
        perror("fork");
        return 1;
    }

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

        vector<unsigned long> pages;
        vector<int> bits;
        vector<int> counts;
        int hand = 0;

        unsigned long refs = 0;
        unsigned long faults = 0;
        unsigned long lastPage = 0;

        // wait for the child to stop
        if (waitpid(ch_pid, &status, 0) == -1)
            return 1;

        while (WIFSTOPPED(status)) {
            // get the cpu registers
            if (ptrace(PTRACE_GETREGS, ch_pid, nullptr, &regs) == -1)
                break;

            // calculate the virtual page number
            unsigned long address = regs.rip;
            unsigned long page = address / pageSize;

            // check if the page has changed
            bool changed = refs == 0 || page != lastPage;

            refs++;

            // use the selected replacement policy
            bool fault;

            if (policy == "fifo")
                fault = fifo(pages, page, n);
            else if (policy == "lru")
                fault = lru(pages, page, n);
            else if (policy == "clock")
                fault = clockPolicy(pages, bits, hand, page, n);
            else
                fault = lfu(pages, counts, page, n);

            if (fault)
                faults++;

            // display the memory reference
            if (!quiet && (verbose || changed)) {
                cout << dec << "[" << refs << "/" << faults
                     << "] At: " << hex << address;

                if (changed)
                    cout << " Page: " << page;

                cout << endl;
            }

            lastPage = page;

            // move to the next instruction
            if (ptrace(PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr) == -1)
                break;

            if (waitpid(ch_pid, &status, 0) == -1)
                break;
        }

        // calculate the page fault percentage
        double percent = 0;

        if (refs > 0)
            percent = 100.0 * faults / refs;

        // print the results
        cout << dec;
        cout << "Page Allocation: " << n
             << ", RefCount: " << refs
             << ", Page Faults: " << faults
             << " (" << fixed << setprecision(4)
             << percent << "%)" << endl;
    }

    return 0;
}
