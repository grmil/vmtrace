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
  unsigned long long mref = 0, pgfault = 0;
  long long curr_page = -1;
};

void usage() {
  printf("Usage: ./vmtrace [-p fifo|lru|clock|lfu] [-n NNNN] [-v] [-q] <COMMAND>\n");
}

Config parse_args(int argc, char *argv[]);
void fifo_policy(unsigned long long pg_num, State state);
void lru_policy(unsigned long long pg_num, State state);
void clock_policy(unsigned long long pg_num, State state);
void lfu_policy(unsigned long long pg_num, State state);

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

      // Get the address and page number of a memory access
      unsigned long long mem_addr = regs.rip;
      unsigned long long pg_num = mem_addr >> PAGE_SHIFT;

      // Run a page replacement algorithm
      if (strcmp(cfg.policy, "fifo") == 0) { fifo_policy(pg_num, state); }
      else if (strcmp(cfg.policy, "lru") == 0) { lru_policy(pg_num, state); }
      else if (strcmp(cfg.policy, "clock") == 0) { clock_policy(pg_num, state); }
      else if (strcmp(cfg.policy, "lfu") == 0) { lfu_policy(pg_num, state); }
      else {
        fprintf(stderr, "Invalid page replacement algorithm\n");
        exit(1);
      }
      
      // Show memory tracing output if enabled
      if (!cfg.quiet) {
        // handle verbose flag
        if (state.curr_page != pg_num) {
          printf("[%llx/%llx] At: %llx Page: %llx\n", state.mref, state.pgfault, mem_addr, pg_num);
          state.curr_page = pg_num;

        } else if (cfg.verbose) {
          printf("[%llx/%llx] At: %llx\n", state.mref, state.pgfault, mem_addr);

        }
      }

      // Step through a single instruction in the child process
      ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr);

      pid_t who = wait(nullptr);
      if (who == -1 || errno) {
        perror("After parent wait");
        break;
      }
    }
    printf("Total memory references: %llx\n", state.mref);
    printf("Total page faults: %llx\n", state.pgfault);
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

void fifo_policy(unsigned long long pg_num, State state) {

}

void lru_policy(unsigned long long pg_num, State state) {

}

void clock_policy(unsigned long long pg_num, State state) {

}

void lfu_policy(unsigned long long pg_num, State state) {

}
