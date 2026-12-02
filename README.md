# vmtrace

A simulator that implements different page replacement algorithms for the
assemply instructions of an executable.

### Usage:

There are two ways to build:

It is recommended to use `cmake`, but there is a Makefile available if needed.

1. Run `make`
2. `mkdir -p build && cmake -S . -B build && cmake --build build`

After building, run:

```
./vmtrace [-p fifo|lru|clock|lfu] [-n NNNN] [-v] [q] <COMMAND>
```

| Flag | Meaning |
|------|---------|
| `-p POLICY` | Page replacement policy: `fifo`, `lru`, `clock`, or `lfu` (default `fifo`) |
| `-n NNNN` | Number of page frames allocated to the process (default 10) |
| `-v` | Verbose: show every traced instruction, not just page changes |
| `-q` | Quiet: show only page faults and the final summary |

Flags before the command belong to `vmtrace`. Everything after the command name
is passed to the traced program.

### Requirement:
Requires Linyx on x86-64 because it uses `ptrace`.

### Examples:

```
./vmtrace -p lru -n 30 ls -l -a
./vmtrace -n 30 -p lru ls -l -a
./vmtrace -q -p clock -n 100 cal
```



### Sample Data comparing algorithms for a linux terminal command:

```
ls -la
```

![page faults by allocation](sample_data/ls_chart.png)
