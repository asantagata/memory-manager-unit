#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>

#define SIZE 64
#define N_PIDS 4
#define PAGE_SIZE 16
#define N_PAGES (SIZE / PAGE_SIZE)
#define DISK_SIZE (2 * N_PIDS * N_PAGES * PAGE_SIZE) + 1

#define TEST_MODE 1 // set to 0 in order to stop printing tables, ram and disk

void postSwap(int,int);
void int_to_hex(int);
void loadPage(int);
void updateTable(int,int,int,int);

unsigned char memory[SIZE];
int tables[N_PIDS];
int in_use[N_PAGES] = {0};
int rr = 0; // round robin -- who to evict for swaps

int disk_calls = 0;

int accumulator[PAGE_SIZE];
const char* hexes = "0123456789ABCDEF";
char accumulator_hex[3] = "";
int getsOverwrittenBy254 = 254;

void mem_status(void) {
	if (TEST_MODE) {
		printf("\nTABLES: %02X %02X %02X %02X", tables[0], tables[1], tables[2], tables[3]);
		for (int i = 0; i < SIZE; i++) {
			if (i % 16 == 0)
				printf("\nPAGE %d: ", i / 16);
			int_to_hex((int) memory[i]);
			printf("%c%c ", accumulator_hex[0], accumulator_hex[1]);
			usleep(10);
		}
		for (int i = 0; i < disk_calls; i++) {
			printf("\nDISK %d: ", i+4);
			loadPage(i + 4);
			for (int j = 0; j < PAGE_SIZE; j++) {
				int_to_hex(accumulator[j]);
				printf("%c%c ", accumulator_hex[0], accumulator_hex[1]);
			}
			usleep(100);
		}
		printf("\n\n");
	}
}

//note: convention that 'page 4' means 'disk page 0', 'page 5' 'disk page 1', etc.
void postSwap(int source, int dest) {
	//printf("replacing %d with %d ... \n", source, dest);
	//printf("this is where we will go if directed to 254: %d\n", getsOverwrittenBy254);
	for (int i = 0; i < N_PIDS; i++) {
		if (tables[i] == source) {
			tables[i] = dest;
			//printf("found!\n");
			return;
		}
		if (tables[i] < N_PAGES) {
			for (int j = 0; j < N_PAGES; j++) {
				if ((int)(memory[tables[i] * PAGE_SIZE + 2 * j + 1]) == source) {
					memory[tables[i] * PAGE_SIZE + 2 * j + 1] = dest;
					//printf("found!\n");
					return;
				}
			}
		} else if (tables[i] < 255) {
			int useTable = tables[i];
			if (tables[i] == 254)
				useTable = getsOverwrittenBy254;
			loadPage(useTable);
			for (int j = 0; j < N_PAGES; j++) {
				//printf("%d, ", accumulator[j * 2 + 1]);
				if (accumulator[j * 2 + 1] == source) {
					updateTable(i, j, dest, -1);
					//printf("found!\n");
					return;
				}
			}
		}
	}
}

void int_to_hex(int i) {
	accumulator_hex[0] = hexes[i / 16];
	accumulator_hex[1] = hexes[i % 16];
	accumulator_hex[2] = '\0';
}

int hex_to_int(char h1, char h2) {
	int d1 = 0, d2 = 0;
	for (char i = 0; i < 16; i++) {
		if (h1 == hexes[i])
			d1 = i;
		if (h2 == hexes[i])
			d2 = i;
	}
	return (d1 * 16) + d2;
}

// load page from disk (with id=4 -> pg0, id=5 -> pg1, ...)
void loadPage(int id) {
	FILE* disk_r = fopen("disk.txt", "r");
	char buf[DISK_SIZE] = "";
	fscanf(disk_r, "%s", buf);
	fclose(disk_r);

	char subbuf[PAGE_SIZE * 2 + 1] = "";
	int starting_point = (PAGE_SIZE * 2 * (id - N_PAGES));
	for (int i = starting_point; i < starting_point + 2 * PAGE_SIZE; i++) {
		subbuf[i - starting_point] = buf[i];
	}
	subbuf[PAGE_SIZE * 2] = '\0';

	for (int i = 0; i < PAGE_SIZE; i++) {
		accumulator[i] = hex_to_int(subbuf[2 * i], subbuf[(2 * i) + 1]);
	}
}

void updateTable(int pid, int which_page, int page, int value) {
	int tables_pid_initial = tables[pid];
	if (tables[pid] == 254)
		tables[pid] = getsOverwrittenBy254;
	if (tables[pid] < N_PAGES) {
		if (value != -1) // if value is -1, we are just rewriting the value
			memory[(tables[pid] * PAGE_SIZE) + (which_page * 2)] = (unsigned char)value; // write permission
		if (page != -1) // if page is -1, we are just rewriting the permission
			memory[(tables[pid] * PAGE_SIZE) + (which_page * 2) + 1] = (unsigned char)page; // write physical frame
	} else {
		// printf("WORRISOME SECTION ENTERED; setting pid %d page %d to location %d and value %d\n", pid, which_page, page, value);
		loadPage(tables[pid]);

		FILE* disk_r = fopen("disk.txt", "r");
		char buf[DISK_SIZE] = "";
		fscanf(disk_r, "%s", buf);
		fclose(disk_r);

		int base_slot = 2 * ((tables[pid] - N_PAGES) * PAGE_SIZE + which_page * 2);

		// write updated ref to buffer
		if (value != -1) {
			int_to_hex(value);
			buf[base_slot] = accumulator_hex[0];
			buf[base_slot + 1] = accumulator_hex[1];
		}

		if (page != -1) {
			int_to_hex(page);
			buf[base_slot + 2] = accumulator_hex[0];
			buf[base_slot + 3] = accumulator_hex[1];
		}

		// write buffer to disk
		FILE* disk_w = fopen("disk.txt", "w");
		fprintf(disk_w, "%s", buf);
		fclose(disk_w);
	}
	tables[pid] = tables_pid_initial;
}

int getNewPage(void) {
	for (int i = 0; i < N_PAGES; i++) {
		if (!in_use[i])
			return i;
	}

	// none free...! retrieve disk
	disk_calls++;

	rr = (rr + 1) % N_PAGES;
	FILE* disk_r = fopen("disk.txt", "r");
	char buf[DISK_SIZE] = "";
	fscanf(disk_r, "%s", buf);
	fclose(disk_r);

	// write evicted page to buffer
	char hex[3];
	for (int i = 0; i < PAGE_SIZE; i++) {
		sprintf(hex, "%02X", (int)memory[(rr * PAGE_SIZE) + i]);
		strcat(buf, hex);
	}

	// write buffer to disk
	FILE* disk_w = fopen("disk.txt", "w");
	fprintf(disk_w, "%s", buf);
	fclose(disk_w);

	in_use[rr] = 0;

	int pages_in_disk = strlen(buf) / (2 * PAGE_SIZE);
	postSwap(rr, pages_in_disk + N_PAGES - 1);
	for (int i = 0; i < PAGE_SIZE; i++)
		memory[(rr * PAGE_SIZE) + i] = (unsigned char)255;

	printf("Swapped frame %d to disk at slot %d\n", rr, pages_in_disk - 1);

	return rr;
}

int swapIn(int id) {
	if (id < N_PAGES)
		return id;

	rr = (rr + 1) % N_PAGES;
	FILE* disk_r = fopen("disk.txt", "r");
	char buf[DISK_SIZE] = "";
	fscanf(disk_r, "%s", buf);
	fclose(disk_r);

	int disk_id = id - N_PAGES;
	char befores[DISK_SIZE] = "";
	char afters[DISK_SIZE] = "";
	for (int i = 0; i < disk_id * PAGE_SIZE * 2; i++) {
		befores[i] = buf[i];
	}
	for (int i = (disk_id + 1) * PAGE_SIZE * 2; i < strlen(buf); i++) {
		afters[i - (disk_id + 1) * PAGE_SIZE * 2] = buf[i];
	}

	// write evicted page to buffer
	char hex[3];
	for (int i = 0; i < PAGE_SIZE; i++) {
		sprintf(hex, "%02X", (int) memory[(rr * PAGE_SIZE) + i]);
		strcat(befores, hex);
	}
	strcat(befores, afters);

	loadPage(id);
	for (int i = 0; i < PAGE_SIZE; i++) {
		// int parsed_i = i + (disk_id * PAGE_SIZE * 2);
		memory[i + (rr * PAGE_SIZE)] = (unsigned char) accumulator[i];
	}

	// write buffer to disk
	FILE* disk_w = fopen("disk.txt", "w");
	fprintf(disk_w, "%s", befores);
	fclose(disk_w);

	int pages_in_disk = strlen(buf) / (2 * PAGE_SIZE);
	getsOverwrittenBy254 = id;
	postSwap(rr, 254);
	postSwap(id, rr);
	postSwap(254, id);

	printf("Swapped frame %d to disk at slot %d\n", rr, disk_id);
	printf("Swapped disk slot %d to frame %d\n", disk_id, rr);

	return rr;
}

int swapInVirtual(int pid, int which_page) {
	int page_location;
	if (tables[pid] < N_PAGES)
		page_location = memory[(tables[pid] * PAGE_SIZE) + (which_page * 2 + 1)];
	else {
		loadPage(tables[pid]);
		page_location = accumulator[which_page * 2 + 1];
	}
	return swapIn(page_location);
}

int main (int argc, char* argv[]) {
	for (int i = 0; i < SIZE; i++)
		memory[i] = (unsigned char)255; // "empty"

	for (int i = 0; i < N_PIDS; i++)
		tables[i] = 255; // 255 = no table for this PID...yet!

	int pid, address, value;
	char instruction[6]; // max instruction length ('store') + 1 for \0

	char params[4][100];

	char line[100];
	char buf[100];

	FILE* disk_clear = fopen("disk.txt", "w");
	fclose(disk_clear);

	FILE* input;
	if (argc > 1)
		input = fopen(argv[1], "r");

	while (1) {
		printf("Instruction? ");
		if (argc == 1)
			scanf(" %s", line);
		else {
			if  (feof(input)) {
				printf("End of file reached.\n");
				break;
			}
			fscanf(input, " %[^\n]s", line);
			printf("%s\n", line);
			usleep(100); // this helps prevent seg faults... don't ask
		}
		int commas=0;
		int current_length=0;
		for (int i = 0; i < strlen(line); i++) {
			if (line[i] == ',') {
				params[commas][current_length] = '\0';
				commas++;
				current_length=0;
			} else {
				params[commas][current_length] = line[i];
				current_length++;
			}
		}
		params[commas][current_length] = '\0';

		pid = atoi(params[0]);
		address = atoi(params[2]);
		value = atoi(params[3]);
		strcpy(instruction, params[1]);

		if (pid < 0 || pid > 3) {
			printf("Error: invalid PID '%d'\n", pid);
			continue;
		}

		if (address < 0 || address > 63) {
			printf("Error: invalid address '%d'\n", address);
			continue;
		}

		if (value < 0 || value > 255) {
			printf("Error: invalid value '%d'\n", value);
			continue;
		}

		if (!strcmp(instruction, "map")) {
			if (value > 1) {
				printf("Error: invalid rw_bit '%d'; use 0=read, 1=read/write\n", value);
				continue;
			}
			if (tables[pid] == 255) { // if no page table for this PID, make one
				int page = getNewPage();
				if (page == -1) {
					printf("Error: No room!\n");
					continue;
				}
				in_use[page] = 1;
				tables[pid] = page;
				printf("Put page table for PID %d into physical frame %d\n", pid, page);
			}
			int which_page = address / PAGE_SIZE;
			unsigned char page_perm;

			if (tables[pid] < N_PAGES)
				page_perm = memory[(tables[pid] * PAGE_SIZE) + (which_page * 2)];
			else {
				loadPage(tables[pid]);
				page_perm = accumulator[which_page * 2];
			}

			if (page_perm == 255) { // if no page for this region, make it
				int page = getNewPage();
				if (page == -1) {
					printf("Error: No room!\n");
					continue;
				}
				in_use[page] = 1;
				updateTable(pid, which_page, page, value);
				printf("Mapped virtual address %d (page %d) into physical frame %d\n", address, which_page, page);
			} else { // just updating permissions
				int page = swapInVirtual(pid, which_page);
				if (page_perm != value) {
					updateTable(pid, which_page, -1, value);
					printf("Updating permissions for virtual page %d (frame %d)\n", which_page, page);
				} else {
					printf("Error: virtual page %d is already mapped with rw_bit=%d\n", which_page, (int) page_perm);
				}
			}
		} else if (!strcmp(instruction, "store")) {
			int which_page = address / PAGE_SIZE;
			if (tables[pid] == 255) {
				printf("Error: No page table for this process\n");
				continue;
			}

			char page_perm;
			if (tables[pid] < N_PAGES)
				page_perm = memory[(tables[pid] * PAGE_SIZE) + (which_page * 2)];
			else {
				loadPage(tables[pid]);
				page_perm = accumulator[which_page * 2];
			}

			if (page_perm == (char)255) {
				printf("Error: No page for address %d\n", address);
				continue;
			}
			if (page_perm == (char)0) {
				printf("Error: writes are not allowed to this page\n");
				continue;
			}
			int id = swapInVirtual(pid, which_page);
			int write_to = (id * PAGE_SIZE) + (address % PAGE_SIZE);
			memory[write_to] = (char)value;
			printf("Stored value %d at virtual address %d (physical address %d)\n", value, address, write_to);
		} else if (!strcmp(instruction, "load")) {
			int which_page = address / PAGE_SIZE;
			if (tables[pid] == 255) {
				printf("Error: No page table for this process\n");
				continue;
			}

			char page_perm;
			if (tables[pid] < N_PAGES)
				page_perm = memory[(tables[pid] * PAGE_SIZE) + (which_page * 2)];
			else {
				loadPage(tables[pid]);
				page_perm = accumulator[which_page * 2];
			}

			if (page_perm == (char)255) {
				printf("Error: No page for address %d\n", address);
				continue;
			}
			int id = swapInVirtual(pid, which_page);
			int read_from = (id * PAGE_SIZE) + (address % PAGE_SIZE);
			unsigned char gleaned = memory[read_from];
			printf("The value %d is at virtual address %d (physical address %d)\n", gleaned, address, read_from);
		} else {
			printf("Error: invalid instruction '%s'\n", instruction);
		}

		mem_status(); // for debugging
	}

}
