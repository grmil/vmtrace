#include <iostream>
#include <vector>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <cerrno>
#include <linux/ptrace.h>
#include <signal.h>
#include <sys/user.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>

struct Config {
  const char *policy = "fifo";
  int num_pages = 10;
  bool verbose = false;
  bool quiet = false;
  char **cmd = nullptr;
};

struct State {
  int num_pages;
  std::vector<unsigned long long> items;
  unsigned long long hits = 0, faults = 0;
};

void usage() {
  printf("Usage: ./vmtrace [-p fifo|lru|clock|lfu] [-n NNNN] [-v] [-q] <COMMAND>\n");
}

Config parse_args(int argc, char *argv[]);
void fifo_policy(State state); 
void lru_policy(State state); 
void clock_policy(State state); 
void lfu_policy(State state); 

int main(int argc, char* argv[]) {

  // Arg parsing outsourced to helper function
  Config cfg = parse_args(argc, argv);
  State state;
  state.num_pages = cfg.num_pages;

  // Start the child process for the simulation
  pid_t ch_pid = fork();
  if (ch_pid == 0) {
    // Tell parent to trace this process
    ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), getpid(), nullptr, nullptr);
    raise(SIGSTOP);
    execvp(cfg.cmd[0], cfg.cmd);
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
    perror("After PTRACE_CONT");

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

      // Run a page replacement algorithm
      if (strcmp(cfg.policy, "fifo") == 0) { fifo_policy(state); }
      else if (strcmp(cfg.policy, "lru") == 0) { lru_policy(state); }
      else if (strcmp(cfg.policy, "clock") == 0) { clock_policy(state); }
      else if (strcmp(cfg.policy, "lfu") == 0) { lfu_policy(state); }
      else {
        fprintf(stderr, "Invalid page replacement algorithm\n");
        exit(1);
      }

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


Config parse_args(int argc, char *argv[]) {
  if (argc < 2) { usage(); exit(0); } 

  Config cfg;
  int curr= 1;
  while (curr < argc && argv[curr][0] == '-' && argv[curr][1] != '\0') {
    switch (argv[curr][1]) {
      case 'p':
        if (++curr >= argc) { usage(); exit(1); }
        cfg.policy = argv[curr];
        break;

      case 'n':
        if (++curr >= argc) { usage(); exit(1); }
        cfg.num_pages = atoi(argv[curr]);
        break;

      case 'v':
        cfg.verbose = true;
        break;

      case 'q':
        cfg.quiet = true;
        break;

      default:
        fprintf(stderr, "Invalid argument: %s\n", argv[curr]);
        usage();
        exit(1);
    } 
    curr++;
  }
  
  // Break if no executable inputted
  if (curr >= argc) { usage(); exit(1); }

  // argv is null-terminated so this is valid for execvp
  cfg.cmd = &argv[curr];
  return cfg;
}

void fifo_policy(State state) {

}

void lru_policy(State state) {

}

void clock_policy(State state) {

}

void lfu_policy(State state) {

}
