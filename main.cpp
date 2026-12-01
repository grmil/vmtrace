#include <iostream>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <sys/errno.h>
#include <linux/ptrace.h>
#include <signal.h>
#include <sys/user.h>
#include <cstdio>

int main(int argc, char* argv[]) {

  // Arg parsing outsourced to helper function
  char *args[] = parse_args(argc, argv);

  // Start the child process for the simulation
  pid_t ch_pid = fork();
  if (ch_pid == 0) {
    // Tell parent to trace this process
    ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
    raise(SIGSTOP);
    execvp(args[0], args);
    perror("exec");
    exit(1);

  } else {
    user_regs_struct regs;

    // Wait for the child to stop before starting the tracing
    wait(nullptr);
    perror("After first wait in parent");

    ptrace((__ptrace_request) PTRACE_SETOPTIONS, ch_pid, nullptr, PTRACE_O_TRACEEXEC);

    ptrace((__ptrace_request) PTRACE_CONT, ch_pid, nullptr, nullptr);
    wait(nullptr);
    perror("After PTRACE_SINGLESTEP");

    while(true) {
      errno = 0;
      ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, nullptr, &regs);

      if (errno) {
        perror("After PTRACE_GETREGS");
        break;
      }

      unsigned long long addr = regs.rip;
      unsigned long long page_num = addr >> PAGE_SHIFT;
      printf("addr=%llx page_num=%llx\n", addr, page_num);

      // Step through a single instruction in the child process
      ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);

      pid_t who = wait(nullptr);
      if (who == -1 || errno) {
        perror("After parent wait");
        break;
      }
    }
    std::cout << "From Parent" << std::endl;
  }
  return 0;
}

char **parse_args(int argc, char *argv[]) {
  if (argc < 2) {
    printf("Usage: ./vmtrace [-p fifo|lru|clock|lfu] [-n NNNN] [-v] [-q] <COMMAND>\n");
    exit(0);
  } 

  // Flags
  char *policy[] = "fifo";
  int num_pages = 10;
  bool verbose = true;
  bool quiet = false;

  int curr= 1;
  while (argv[curr][0] == '-' && argv[curr][1] != '\0') {
    switch (argv[curr][1]) {
      case 'p':
        curr++;
        policy = argv[curr];
        break;

      case 'n':
        curr++;
        num_pages = (int)argv[curr];
        break;

      case 'v':
        verbose = true;
        break;

      case 'q':
        quiet = true;
        break;

      default:
        break;
    } 
  }
  // TODO: parse the rest of the cmd
  return {policy, num_pages, verbose, quiet, cmd};
}

int fifo-policy() {

  return 0;
}

int lru-policy() {

  return 0;
}
int clock-policy() {

  return 0;
}

int lfu-policy() {

  return 0;
}
