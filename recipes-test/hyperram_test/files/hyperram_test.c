/* Copyright (C) 2026 Alif Semiconductor - All Rights Reserved.
 * Use, distribution and modification of this code is permitted under the
 * terms stated in the Alif Semiconductor Software License Agreement
 *
 * You should have received a copy of the Alif Semiconductor Software
 * License Agreement with this file. If not, please write to:
 * contact@alifsemi.com, or visit: https://alifsemi.com/license
 *
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef  unsigned char u8;

#define PAGE_SIZE   0x1000
#define DATA        0xA5
#define SAFETY_MB   1
/* Minimum coverage after the safety margin. */
#define MIN_TEST_MB 2
#define BYTES_PER_KB         1024U
#define BYTES_PER_MB         (BYTES_PER_KB * BYTES_PER_KB)
#define MAX_MISMATCH_PRINTS  10

static unsigned long available_mb;

size_t get_available_memory(void)
{
	FILE *fp;
	char line[128];
	unsigned long mem_available_kb = 0;
	unsigned long usable_mb;

	fp = fopen("/proc/meminfo", "r");
	if (!fp) {
		perror("Failed to open /proc/meminfo");
		return 0;
	}

	while (fgets(line, sizeof(line), fp)) {
		if (sscanf(line, "MemAvailable: %lu kB",
			   &mem_available_kb) == 1)
			break;
	}

	fclose(fp);

	/* Convert to whole MB. Keep the raw figure for the report. */
	available_mb = mem_available_kb / BYTES_PER_KB;

	/*
	 * Leave SAFETY_MB free. A result below that is too small to
	 * touch: do not malloc or write.
	 */
	if (available_mb <= SAFETY_MB) {
		printf("Available memory %lu MB is below the minimum of %d MB.\n",
		       available_mb, SAFETY_MB);
		return 0;
	}

	/* Subtract safety margin */
	usable_mb = available_mb - SAFETY_MB;

	/*
	 * Fail if the test cannot cover MIN_TEST_MB. MemAvailable of
	 * about 2 MB becomes a 1 MB run and must not print TEST PASSED.
	 */
	if (usable_mb < MIN_TEST_MB) {
		printf("Usable memory %lu MB is below the minimum test size of %d MB.\n",
		       usable_mb, MIN_TEST_MB);
		printf("Not accessing memory.\n");
		return 0;
	}

	printf("Available memory for testing: %lu MB\n",
	       usable_mb);

	return (size_t)usable_mb * BYTES_PER_MB;
	}

int main(void)
{
	u8 *vptr;
	size_t test_size;
	size_t iterations;
	size_t count = 0;
	size_t i;
	size_t errors = 0;

	/* Get test size from /proc/meminfo */
	test_size = get_available_memory();

	if (test_size == 0) {
		printf("\n=====================================\n");
		printf("             TEST FAILED\n");
		printf("=====================================\n");
		return 1;
	}

	iterations = test_size / PAGE_SIZE;

	/* Allocate memory */
	vptr = malloc(test_size);

	if (!vptr) {
		printf("Memory allocation failed.\n");
		return 1;
	}

	printf("\nMemory allocation successful.\n");
	printf("Starting memory write...\n\n");

	/* Write memory */
	while (count < iterations) {
		size_t offset = count * PAGE_SIZE;
		size_t chunk_size = PAGE_SIZE;

		if (offset + chunk_size > test_size)
			chunk_size = test_size - offset;

		memset(vptr + offset, DATA, chunk_size);

		printf("Count %zu: Wrote at virtual address %p\n",
		       count, (void *)(vptr + offset));

	count++;
	}

	printf("\nMemory write completed.\n");

	/* Verify memory */
	printf("\nStarting memory validation...\n");

	for (i = 0; i < test_size; i++) {
		if (vptr[i] != DATA) {
			errors++;
			if (errors <= MAX_MISMATCH_PRINTS) {
				printf("Mismatch at offset 0x%zx: Expected 0x%02X, Got 0x%02X\n",
				       i, DATA, vptr[i]);
			}
		}
	}

	/* Test result */
	printf("\n=====================================\n");
	printf("             TEST RESULT\n");
	printf("=====================================\n");
	printf("Available memory : %lu MB\n", available_mb);
	printf("Safety margin    : %d MB\n", SAFETY_MB);
	printf("Requested memory : %zu MB\n",
	       test_size / BYTES_PER_MB);
	printf("Written memory   : %zu bytes\n", test_size);
	printf("Verified memory  : %zu bytes\n",
	       test_size - errors);
	printf("Total errors     : %zu\n", errors);

	if (errors == 0) {
		printf("\n=====================================\n");
		printf("             TEST PASSED\n");
		printf("=====================================\n");
	} else {
		printf("\n=====================================\n");
		printf("             TEST FAILED\n");
		printf("=====================================\n");
	}

	/* Free allocated memory */
	printf("\nFreeing allocated memory...\n");
	free(vptr);
	printf("All allocated memory freed successfully.\n");

	return (errors == 0) ? 0 : 1;
}
