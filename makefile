all: mmu

mmu: mmu.c
	gcc -o mmu mmu.c

clean:
	rm -f mmu
