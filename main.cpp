#include <vector>
#include <cstdio>
#include <algorithm>
#include <deque>
#include <unordered_set>
#include <unordered_map>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <signal.h>
#include <sys/user.h>

// Used to pass options to main after being parsed
struct Config {
  const char *policy = "fifo";
  int num_pages = 10;
  bool verbose = false;
  bool quiet = false;
  char **cmd = nullptr;
};

// Holds the virtual memory data
// Passed between algs and functions and updated
struct State {
  size_t num_pages;
  bool if_fault = false;
  unsigned long long mref = 0, pgfault = 0;
  unsigned long long curr_page = ~0ULL;
  std::unordered_set<unsigned long long> in_mem;

  std::deque<unsigned long long> queue;

  std::vector<unsigned long long> slots;
  std::vector<bool> ref;
  size_t clock_pointer = 0;

  std::unordered_map<unsigned long long, int> count;
};

void usage() {
  printf("Usage: ./vmtrace [-p fifo|lru|clock|lfu] [-n NNNN] [-v] [-q] <COMMAND>\n");
}

// Declarations
Config parse_args(int argc, char *argv[]);
void fifo_policy(unsigned long long pg_num, State &state);
void lru_policy(unsigned long long pg_num, State &state);
void clock_policy(unsigned long long pg_num, State &state);
void lfu_policy(unsigned long long pg_num, State &state);

int main(int argc, char* argv[]) {

  // Arg parsing outsourced to helper function
  Config cfg = parse_args(argc, argv);
  State state;
  state.num_pages = (size_t)cfg.num_pages;

  // Start the child process for the simulation
  pid_t ch_pid = fork();
  if (ch_pid == -1) {
    perror("fork");
    return 1;
  }

  if (ch_pid == 0) {
    // Tell parent to trace this process
    ptrace(static_cast<__ptrace_request>(PTRACE_TRACEME), 0, nullptr, nullptr);
    raise(SIGSTOP);
    execvp(cfg.cmd[0], cfg.cmd);
    perror("exec");
    _exit(1);

  } else {
    int status;

    // Wait for the child to stop before starting the tracing
    if (waitpid(ch_pid, &status, 0) == -1) {
      perror("waitpid");
      return 1;
    }

    // Set child to be traced
    if (ptrace((__ptrace_request) PTRACE_SETOPTIONS, ch_pid, nullptr, PTRACE_O_TRACEEXEC | PTRACE_O_EXITKILL) == -1) {
      perror("PTRACE_SETOPTIONS");
      return 1;
    }

    // Use CONT to prevent excess output
    if (ptrace((__ptrace_request) PTRACE_CONT, ch_pid, nullptr, nullptr) == -1) {
      perror("PTRACE_CONT");
      return 1;
    }

    // Parent waits for child before running page replacement alg
    if (waitpid(ch_pid, &status, 0) == -1) {
      perror("waitpid");
      return 1;
    }

    // Safe exiting if child exits
    if (WIFEXITED(status) || WIFSIGNALED(status)) return 1;

    user_regs_struct regs;
    while(true) {
      // Get each instruction instead of just sycalls
      if (ptrace((__ptrace_request) PTRACE_GETREGS, ch_pid, nullptr, &regs) == -1) {
        perror("PTRACE_GETREGS");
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
        // Handle children if alg validation fails
        fprintf(stderr, "Invalid page replacement algorithm\n");
        kill(ch_pid, SIGKILL);
        waitpid(ch_pid, nullptr, 0);
        exit(1);
      }

      state.mref++;
      
      // Show memory tracing output if enabled
      if (!cfg.quiet) {
        // handle verbose flag
        if (state.curr_page != pg_num) {
          printf("[%llu/%llu] At: %llx  Page: %llx\n", state.mref, state.pgfault, mem_addr, pg_num);
          state.curr_page = pg_num;

        } else if (cfg.verbose) {
          printf("[%llu/%llu] At: %llx\n", state.mref, state.pgfault, mem_addr);

        }

      } else {
        // Handle output for quiet mode
        if (state.if_fault) {
          printf("Page Fault #%llu At: %llx\n", state.pgfault, mem_addr);
          state.if_fault = false;
        }
      }

      // Step through a single instruction in the child process
      if (ptrace((__ptrace_request) PTRACE_SINGLESTEP, ch_pid, nullptr, nullptr) == -1) {
        perror("PTRACE_SINGLESTEP");
        break;
      }

      if (waitpid(ch_pid, &status, 0) == -1) {
        perror("waitpid");
        break;
      }

      // Exit the loop without raising unnecessary errors
      if (WIFEXITED(status) || WIFSIGNALED(status)) break;
    }

    // Calculates page fault percentage for output
    double pf_percent = state.mref ? 100.0 * state.pgfault / state.mref : 0.0;

    // Summary output
    printf("\nPage Allocation: %zu, RefCount: %llu, Page Faults: %llu (%.4f%%)\n", state.num_pages, state.mref, state.pgfault, pf_percent);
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

      case 'n': {
        // enforcing positive page counts
        if (++curr >= argc) { usage(); exit(1); }
        char *end;
        long n = strtol(argv[curr], &end, 10);
        if (*end != '\0' || n <= 0) {
          fprintf(stderr, "Page count must be a positive integer\n");
          usage();
          exit(1);
        }
        cfg.num_pages = (int)n;
        break;
      }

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

void fifo_policy(unsigned long long pg_num, State &state) {
  // Do nothing if we get a hit
  if (state.in_mem.count(pg_num)) return;
  
  state.pgfault++;
  state.if_fault = true;

  // Kick out if mem is full
  if (state.queue.size() == state.num_pages) {
    state.in_mem.erase(state.queue.front());
    state.queue.pop_front();
  }

  // Load in new page
  state.queue.push_back(pg_num);
  state.in_mem.insert(pg_num);
}

void lru_policy(unsigned long long pg_num, State &state) {
  // Update recency value for hit
  if (state.in_mem.count(pg_num)) {
    if (state.queue.back() == pg_num) return;
    state.queue.erase(std::find(state.queue.begin(), state.queue.end(), pg_num));
    state.queue.push_back(pg_num);
    return;
  }

  state.pgfault++;
  state.if_fault = true;

  // Kick out if mem is full
  if (state.queue.size() == state.num_pages) {
    state.in_mem.erase(state.queue.front());
    state.queue.pop_front();
  }

  // Load in new page
  state.queue.push_back(pg_num);
  state.in_mem.insert(pg_num);
}

void clock_policy(unsigned long long pg_num, State &state) {
  // Hit, state.count is used as an O(1) lookup by tracking where pg_num is
  // stored in the 'clock'
  if (state.in_mem.count(pg_num)) {
    state.ref[state.count[pg_num]] = true;
    return;
  }

  state.pgfault++;
  state.if_fault = true;

  // Not full yet, fill next empty spot
  if (state.slots.size() < state.num_pages) {
    state.count[pg_num] = state.slots.size();
    state.slots.push_back(pg_num);
    state.ref.push_back(true);
    state.in_mem.insert(pg_num);
    return;
  }

  // Advance clock hand, give second chance when ref=1
  while (state.ref[state.clock_pointer]) {
    state.ref[state.clock_pointer] = false;
    state.clock_pointer = (state.clock_pointer + 1) % state.num_pages;
  }

  // When ref=0, kick out page
  unsigned long long victim = state.slots[state.clock_pointer];
  state.in_mem.erase(victim);
  state.count.erase(victim);

  // Load in new page into slot that was just emptied and move pointer forward
  state.slots[state.clock_pointer] = pg_num;
  state.ref[state.clock_pointer] = true;
  state.count[pg_num] = state.clock_pointer;
  state.in_mem.insert(pg_num);
  state.clock_pointer = (state.clock_pointer + 1) % state.num_pages;
}

void lfu_policy(unsigned long long pg_num, State &state) {
  // Increase freq tracker if we get a hit
  if (state.in_mem.count(pg_num)) {
    state.count[pg_num]++;
    return;
  }

  state.pgfault++;
  state.if_fault = true;

  // Kick out if mem is full
  if (state.in_mem.size() == state.num_pages) {
    auto victim = state.in_mem.begin(); 
    for (auto it = state.in_mem.begin(); it != state.in_mem.end(); ++it) {
      if (state.count[*it] < state.count[*victim]) victim = it;
    }

    state.count.erase(*victim);
    state.in_mem.erase(victim);
  }

  // Load in new page
  state.in_mem.insert(pg_num);
  state.count[pg_num] = 1;
}
