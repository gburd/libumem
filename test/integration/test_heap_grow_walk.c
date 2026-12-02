/*
 * CDDL HEADER START
 *
 * The contents of this file are subject to the terms of the
 * Common Development and Distribution License, Version 1.0 only
 * (the "License").  You may not use this file except in compliance
 * with the License.
 *
 * CDDL HEADER END
 */

/*
 * Growing the mmap heap must not walk every span it already has.
 *
 * THE DEFECT.  Every growth of the default mmap heap reserves a new mapping
 * and adds it to the top-level arena (mmap_top) with _vmem_extend_alloc().
 * That arena keeps its spans sorted by address, and three places walked the
 * list from the HIGHEST span down: vmem_extend_unlocked() looking for a span
 * the new range touches, vmem_span_create() looking for the insertion point,
 * and (debug builds) the ASSERT(!vmem_contains()) in front of them.  The
 * kernel rarely maps a new reservation next to the last one -- illumos and
 * Linux map each below it -- so all three walked the whole list on every
 * growth.  N oversize or memalign() allocations held at once cost O(N^2):
 * memalign(64, 32 KiB) x 6,000 went from 12 to 123 us per call on FreeBSD,
 * and 33 us against 6.3 us for illumos's own libumem on OpenIndiana.
 *
 * WHAT THIS TESTS.  Hold NHOLD memalign(64, 32 KiB) on the default heap,
 * each importing its own span into mmap_top, and read mmap_top's
 * vk_contains_search: the span-list steps those three walks took.
 *
 *   PASS: fewer than 64 steps per growth on average (a sorted list that is
 *         found from either end in O(1) when the range lies beyond it).
 *   FAIL: more.  Pre-fix the average is ~NHOLD/2 per growth (one walk
 *         over the half-built list), so ~2,000 for NHOLD = 4,000.
 *   SKIP: not the mmap heap (UMEM_OPTIONS=backend=sbrk grows adjacently),
 *         or mmap_top could not be found.
 *
 * A step count, not a timing: the cost shows as time only at thousands of
 * spans, and a timing bar would measure the box.
 */
#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "umem_impl.h"
#include "sys/vmem_impl_user.h"
#include "vmem_base.h"

#define	NHOLD	4000
#define	OBJ	(32 * 1024)

extern void *umem_memalign(size_t, size_t);

int
main(void)
{
	static void *held[NHOLD];
	vmem_t *top;
	uint64_t before, after, steps;
	int i;

	if (umem_memalign(64, OBJ) == NULL) {
		printf("SKIP: umem_memalign failed at the first call\n");
		return (77);
	}
	if (vmem_backend != VMEM_BACKEND_MMAP) {
		printf("SKIP: not the mmap heap (vmem_backend=%u)\n",
		    vmem_backend);
		return (77);
	}
	top = vmem_heap != NULL ? vmem_heap->vm_source : NULL;
	if (top == NULL || strcmp(top->vm_name, "mmap_top") != 0) {
		printf("SKIP: mmap_top not found\n");
		return (77);
	}

	before = top->vm_kstat.vk_contains_search;
	for (i = 0; i < NHOLD; i++) {
		held[i] = umem_memalign(64, OBJ);
		if (held[i] == NULL) {
			printf("FAIL: umem_memalign returned NULL at %d\n", i);
			return (1);
		}
	}
	after = top->vm_kstat.vk_contains_search;
	steps = after - before;

	printf("%d memalign(64, %d): mmap_top span-walk steps %llu "
	    "(%.1f per allocation)\n", NHOLD, OBJ,
	    (unsigned long long)steps, (double)steps / NHOLD);
	if (steps >= 64ULL * NHOLD) {
		printf("RESULT: FAIL (heap growth walks the span list: "
		    "O(spans) per growth)\n");
		return (1);
	}
	printf("RESULT: PASS\n");
	return (0);
}
