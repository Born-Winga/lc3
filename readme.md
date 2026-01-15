````markdown
# LC-3 Virtual Machine (C)

A small LC-3 virtual machine written in C, built as a learning project.  
It loads `.obj` files, executes the LC-3 instruction set, handles memory-mapped I/O, and supports the standard TRAP routines.

## Features
- Full LC-3 instruction set (ADD, AND, NOT, BR, LD/LDI/LDR, ST/STI/STR, LEA, JSR/JSRR, JMP/RET)
- Memory-mapped keyboard input using `poll()`
- Terminal input handling via `termios`
- Endianness correction when loading LC-3 object files
- Works with real LC-3 programs

## Build & Run

```bash
gcc lc3.c -o lc3
./lc3 program.obj
````

Example:

```bash
./lc3 2048.obj
```

## References

* TRAP routines and design notes: [https://www.jmeiners.com/lc3-vm/#trap-routines](https://www.jmeiners.com/lc3-vm/#trap-routines)
* LC-3 Instruction Set Architecture (ISA) PDF: [https://www.jmeiners.com/lc3-vm/supplies/lc3-isa.pdf](https://www.jmeiners.com/lc3-vm/supplies/lc3-isa.pdf)

## Notes

This VM was implemented to understand:

* how a CPU fetch/decode/execute cycle works
* how instructions are encoded and decoded
* how memory-mapped I/O and TRAP routines interact with the VM
* how terminal input buffering affects interactive programs
