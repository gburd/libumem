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
 * P6.4 regression: per-cache footprint, and VMAs left behind by destroy.
 *
 * THE DEFECT.  umem_cache_create() made three page-rounded mmap()s per cache
 * -- two depot arrays and the rseq array -- each holding ncpus x 64 B, i.e.
 * 512 B on an 8-CPU box in a 4 KiB page.  12 KB of an 18.6 KB per-cache
 * footprint was page rounding.  And umem_cache_destroy() munmap()ed three
 * holes into whatever the kernel had merged those mappings into, so 50,000
 * destroyed caches left 29,159 VMAs (44 % of vm.max_map_count) behind for
 * caches that no longer existed.
 *
 * WHAT THIS TESTS, with N = 2,000 caches (the property is per-cache; 2,000 is
 * enough to make both numbers unambiguous and runs in about a second):
 *
 *   footprint:  (RSS after creating N) - (RSS before) / N  <  FOOTPRINT_MAX
 *   VMA leak:   (VMAs after destroying all N) - (VMAs before creating)  <  VMA_LEAK_MAX
 *
 * Pre-fix on 8 CPUs: ~18.6 KB/cache and ~0.6 VMAs left per destroyed cache
 * (5,930 for 10k).  Post-fix: the three arrays share one mapping that is
 * exactly as large as their contents, so footprint is dominated by the
 * descriptor and one live slab, and destroy leaves at most one hole per
 * cache -- and adjacent holes merge back.
 *
 * The thresholds scale with umem_max_ncpus: the descriptor's cache_cpu[] is
 * 128 B x ncpus and is legitimately part of the footprint.  On a 192-CPU box
 * (ncpus rounded to 256) the descriptor alone is 33 KB; that is P6.4b (3),
 * not this test.  FOOTPRINT_MAX is therefore 12 KB + 128 B x ncpus.
 *
 * THE FOOTPRINT ARM IS MEASURED AT 8 CPU SLOTS (UMEM_OPTIONS=concurrency=8,
 * set by the caller; see below), not the host's count.  P6.4's defect is
 * page rounding, which adds most of a page per per-CPU array per cache; at
 * 32 slots or more each array already fills whole pages, so the defect
 * adds nothing and no limit can see it.  Measured on a 48-CPU host, the
 * pre-P6.4 build (e00fdf2^) against 4.4.2, bytes per cache: 18,997 vs
 * 13,035 at 8 slots, 21,288 vs 17,565 at 16, 25,384 vs 25,757 at 32, and
 * the same from there up (37,672 vs 38,045 at 64).  Run at the host's
 * count, the arm therefore failed every correct build above 8 CPUs (the
 * limit counts only cache_cpu[], not the two 128 B depot maglists and the
 * rseq slot each CPU also costs) while unable to catch the regression it
 * exists for.  At 8 slots the limit is 13,312 and the build is 13,035.
 */

#include "umem.h"
#include "../portable_meminfo.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * umem_base.h's, declared here: on macOS its Solaris thread_t and the Mach
 * thread_t that portable_meminfo.h pulls in cannot share a file.
 */
extern uint32_t umem_max_ncpus;

#define	NCACHES		2000
#define	VMA_LEAK_MAX	200		/* was ~1,200 at this N pre-fix */
#define	NCPU_SLOTS	8	/* where the footprint arm can see P6.4 */

static long
rss_kb(void)
{
	return (pm_rss_kb());
}

static long
vma_count(void)
{
	return (pm_vma_count());
}

int
main(void)
{
	static umem_cache_t *caches[NCACHES];
	static void *objs[NCACHES];
	char name[64];
	long rss0, rss1, vma0, vma1, vma2;
	long per_cache_bytes, footprint_max, leaked;
	int i, fails = 0;
	void *warm;

	/*
	 * Pin the CPU-slot count before libumem starts (it reads UMEM_OPTIONS
	 * in umem_init(), on the first allocation): see NCPU_SLOTS above.  A
	 * caller's own UMEM_OPTIONS wins, so the arm can still be run at any
	 * count by hand.
	 */
	if (getenv("UMEM_OPTIONS") == NULL)
		(void) setenv("UMEM_OPTIONS", "concurrency=8", 0);

	warm = umem_alloc(64, UMEM_DEFAULT);
	if (warm != NULL)
		umem_free(warm, 64);

	footprint_max = 12 * 1024 + 128L * umem_max_ncpus;

	rss0 = rss_kb();
	vma0 = vma_count();

	for (i = 0; i < NCACHES; i++) {
		(void) snprintf(name, sizeof (name), "p64_%d", i);
		caches[i] = umem_cache_create(name, 64, 0, NULL, NULL, NULL,
		    NULL, NULL, 0);
		if (caches[i] == NULL) {
			printf("SKIP: umem_cache_create failed at %d\n", i);
			return (77);
		}
		/* One live object so each cache has a real slab, as in use. */
		objs[i] = umem_cache_alloc(caches[i], UMEM_DEFAULT);
	}
	rss1 = rss_kb();
	vma1 = vma_count();

	for (i = 0; i < NCACHES; i++) {
		if (objs[i] != NULL)
			umem_cache_free(caches[i], objs[i]);
		umem_cache_destroy(caches[i]);
	}
	vma2 = vma_count();

	per_cache_bytes = (rss1 - rss0) * 1024L / NCACHES;
	leaked = vma2 - vma0;

	printf("ncpus=%u caches=%d\n", umem_max_ncpus, NCACHES);
	printf("footprint: %ld bytes/cache (max %ld)\n", per_cache_bytes,
	    footprint_max);
	printf("vmas: before=%ld with_caches=%ld after_destroy=%ld "
	    "leaked=%ld (max %d)\n", vma0, vma1, vma2, leaked, VMA_LEAK_MAX);

#if defined(__APPLE__)
	/*
	 * Both limits were calibrated on Linux, at 4 KiB pages and 64-byte
	 * lines, and neither holds on Apple silicon for reasons that are not
	 * this test's defects.  Its 16 KiB pages and 128-byte lines make one
	 * live slab page 16 KiB and the per-CPU block 16 KiB at 64 ncpus
	 * (50,184 B/cache measured at 4dbd9fa and since).  And a freed 16 KiB
	 * heap page is remapped there, not advised (pal_mem.h), which splits
	 * its map entry: 2,000 destroys left 2,585 entries behind with
	 * MADV_DONTNEED and 4,183 with the remap, bounded under reuse and
	 * with no kernel limit near.  The numbers are printed above.
	 */
	printf("SKIP: limits calibrated for 4 KiB pages, 64-byte lines and "
	    "Linux VMAs; none for macOS\n");
	return (77);
#elif defined(__FreeBSD__)
	/*
	 * Before 4.4.1 this test read /proc, which FreeBSD does not mount, and
	 * passed with RSS 0 and a VMA count of -1.  Measured on FreeBSD 15.1,
	 * both limits fail with ASLR on (the default: 20,150 B/cache, 4,380
	 * entries left by 2,000 destroys, before and after 2e6b527's discard
	 * change alike) and the VMA arm passes with it off (`proccontrol -m
	 * aslr -s disable`: 0 left, 15,470 B/cache).  ASLR makes mmap(NULL)
	 * place each of the heap's small reservations megabytes from the last,
	 * so every live slab page is its own map entry; 2,000 adjacent
	 * anonymous commits make one entry there.  That is not the P6.4
	 * defect, and FreeBSD has no vm.max_map_count to exhaust.  The numbers
	 * are printed above; the mechanism is pinned on Linux.
	 */
	printf("SKIP: limits calibrated for Linux; FreeBSD ASLR scatters the "
	    "heap's reservations, and it has no vm.max_map_count\n");
	return (77);
#elif defined(__sun) || defined(__illumos__)
	/*
	 * Before 4.4.1 this test read /proc/self/maps, which illumos does not
	 * have, and passed vacuously.  Counting /proc/self/map, the VMA arm
	 * reads 276 entries left by 2,000 destroys on OpenIndiana x86 (16
	 * CPUs) at 4.4.0 and at 4.4.1 alike, each a small RW heap mapping, and
	 * 60 on a 2-CPU UltraSPARC; UMEM_OPTIONS=backend=sbrk leaves 0.
	 * illumos has no vm.max_map_count for them to exhaust, so the arm's
	 * limit guards nothing there.  The footprint arm still applies.
	 */
	if (per_cache_bytes > footprint_max) {
		printf("FAIL: %ld bytes per cache exceeds %ld -- per-CPU arrays "
		    "are page-rounded mmaps again\n", per_cache_bytes,
		    footprint_max);
		return (1);
	}
	printf("SKIP: footprint passes; the VMA limit is calibrated for "
	    "Linux's vm.max_map_count, which illumos does not have\n");
	return (77);
#endif
	if (per_cache_bytes > footprint_max) {
		printf("FAIL: %ld bytes per cache exceeds %ld -- per-CPU arrays "
		    "are page-rounded mmaps again\n", per_cache_bytes,
		    footprint_max);
		fails++;
	}

	/*
	 * THE VMA ARM took two fixes, and the first one's regression test
	 * (this arm) is what showed it.  Collapsing the three per-cache mmaps
	 * into one (e00fdf2) fixed footprint but NOT this: 1,134 -> 1,216.
	 * /proc/self/maps showed two populations: (a) single 4 KiB PROT_NONE
	 * holes -- freed cache DESCRIPTOR pages, remapped by vmem_mmap_free
	 * (P6.2, fixed by MADV_DONTNEED below a guard size, ab8a73d); and
	 * (b) single 4 KiB RW islands -- heap pages orphaned when the
	 * per-cache mapping BETWEEN them was munmap()ed, because mmap(NULL)
	 * hands out addresses top-down and interleaves everything.  Fixed by
	 * taking the per-CPU block from umem_cache_arena, which never
	 * unmaps.  Pre-both: 1,134.  After (a) only: 1,066.  After both: see
	 * the RESULT line.
	 */
	if (leaked > VMA_LEAK_MAX) {
		printf("FAIL: destroying %d caches left %ld VMAs behind -- "
		    "either freed heap pages are PROT_NONE-remapped (P6.2) or "
		    "per-cache state is being munmap()ed between heap pages "
		    "(P6.4)\n", NCACHES, leaked);
		fails++;
	}
	if (fails) {
		printf("RESULT: FAIL (%d)\n", fails);
		return (1);
	}
	printf("RESULT: PASS (%ld bytes/cache, %ld VMAs left by %d destroys)\n",
	    per_cache_bytes, leaked, NCACHES);
	return (0);
}
