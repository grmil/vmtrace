CXX ?= g++
CXXFLAGS ?= -Wall -Wextra -std=c++17 -O2

all: vmtrace

vmtrace: main.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

# Optional test program
short-loop: short-loop.asm
	nasm -f elf64 short-loop.asm -o short-loop.o
	ld -o short-loop short-loop.o

clean:
	rm -f vmtrace short-loop short-loop.o

.PHONY: all clean
