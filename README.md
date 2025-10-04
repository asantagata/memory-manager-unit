# Memory Manager Unit
This project was done by Alexander Santagata for CS 3013 (Operating Systems) at WPI in February 2024.
This project is a C-based simulation of a multi-process memory management unit which allocates pages of virtual memory from frames of physical memory for several processes as controlled by a user or script.
It uses an array to represent RAM and a file "disk.txt" to represent disk.

## This folder contains all necessary files for Project 3 of this class:
- README.txt: an overview of the Project; you are here
- mmu.c: the source code for this project, a simulated "memory management unit" which runs commands to manipulate 16-byte "pages" of memory on its "64-byte RAM" (a 64-char array) and a "disk" (a text file)
- disk.txt: the "disk" referenced by mmu.c; cleaned at the beginning of each run
- example1,2,3.txt: example instruction files for input
- makefile: can be used to efficiently control compilation and cleanup (see below)
- solution_output.txt: a sample output of the program with input from stdin and each of 3 example instruction files

## Problem explanation:
This program takes instructions of the format (PID,instruction,address,value).
"PID" must be an integer [0,3].
"instruction" must be one of "map", "store", "load".
"address" must be an integer [0,63].
"value" must be an integer [0,255].

## Each of 4 processes with unique PIDs may have:
- up to 4 16-byte "pages" to read and write from, corresponding to virtual addresses [0,15], [16,31], etc.
- 1 "page table" detailing the locations of those pages and the MMU's access to them
Thus there are a maximum of 20 pages.
Pages have IDs in the range [0,19]. Page IDs 0-3 reference pages in RAM and pages 4-19 reference pages in disk.

## Swapping:
Sometimes, a new page is being created in RAM and some page in RAM must be moved to disk. When this happens:
- the page's contents are written to disk
- any page table entry referencing that page are updated accordingly
- a bit is flipped indicating that this page in RAM is no longer in use.
Sometimes, a page in disk is referenced and therefore must be swapped with some page in RAM. When this happens:
- a temporary buffer representing the disk is read in
- the contents of the page currently in RAM are substituted into the correct page of this buffer ("temp = *a")
- the page currently in disk is read in and moved into RAM ("*a = *b")
- the updated buffer is written to disk ("*b = temp")
- the page table entry for the page ID which moved to disk is rewritten to nonexistent page ID "254"
- the page table entry for the page ID which moved to RAM is rewritten to the page ID which moved to disk
- the page table entry for nonexistent page ID "254" is rewritten to the page ID which moved to RAM
Note that all swaps are done on a round-robin basis starting at PID=1 and proceeding to 2,3,0,1,2,3,0...

## Instruction "map":
Map designates a page of RAM corresponding to the PID and address.
- If the PID does not already have a page table, the MMU creates that page table in RAM, swapping another page to disk if necessary.
- If the page referenced by the address does not already exist, the MMU creates that page in RAM (swapping another page to disk if necessary) and adds an entry referencing it to the PID's page table.
- If the page does already exist, the value is used to update the bit representing the MMU's permissions to this page, where 0 means 'read-only' and 1 means 'read or write'.
- If the page does already exist and the permission bit already matches the value, an error is thrown.
The parameter 'value' must be either 0 or 1 in a call to map or an error is thrown.

## Instruction "store":
- If the PID does not already have a page table, an error is thrown.
- If the page referenced by the address does not already exist, an error is thrown.
- If the page is read-only (permission bit = 0), an error is thrown.
- The page referenced by the address is moved to RAM, swapping another page to disk if necessary.
- The given value is stored in this address.

## Instruction "load":
- If the PID does not already have a page table, an error is thrown.
- If the page referenced by the address does not already exist, an error is thrown.
- The page referenced by the address is moved to RAM, swapping another page to disk if necessary.
- The value at the given address is output.
Note that the parameter 'value' is never used but must still be supplied.

## Notes on output:
In mmu.c, the macro TEST_MODE is enabled by default. With TEST_MODE enabled, the MMU outputs all data from page table directories, RAM, and disk after each instruction. With TEST_MODE disabled, the MMU outputs only the default output.

## To use makefile:
To compile: make
To remove all executables: make clean
To run with input taken from stdin: ./mmu
To run with input taken from newline-separated command file 'example1.txt': ./mmu example1.txt

We only tested our programs by alternating between problematic outputs and the "nano" code interface. No debuggers were used.
