CXX = g++
CXXFLAGS = -std=c++14

all: vmtrace short-loop

vmtrace: main.cpp
	$(CXX) $(CXXFLAGS) main.cpp -o vmtrace

short-loop: short-loop.asm
	nasm -f elf64 short-loop.asm -o short-loop.o
	ld short-loop.o -o short-loop
	rm -f short-loop.o

clean:
	rm -f vmtrace short-loop short-loop.o

.PHONY: all clean
