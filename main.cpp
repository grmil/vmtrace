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
  pid_t ch_pid = fork();
  if (ch_pid == 0) {
    // Tell parent to trace this process
    ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
    raise(SIGSTOP); // stop myself so the parent can start tracing
    char *args[] = {(char *)"./short-loop", NULL};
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
      unsigned long long page_num = addr >> 12; // TODO: change this to
                                                // read from actual page
                                                // size or take a param
                                                // instead of using 4KB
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

