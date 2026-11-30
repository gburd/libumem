/*
 * CDDL HEADER START
 *
 * The contents of this file are subject to the terms of the
 * Common Development and Distribution License (the "License").
 * You may not use this file except in compliance with the License.
 *
 * You can obtain a copy of the license at usr/src/OPENSOLARIS.LICENSE
 * or http://www.opensolaris.org/os/licensing.
 * See the License for the specific language governing permissions
 * and limitations under the License.
 *
 * When distributing Covered Code, include this CDDL HEADER in each
 * file and include the License file at usr/src/OPENSOLARIS.LICENSE.
 * If applicable, add the following below this CDDL HEADER, with the
 * fields enclosed by brackets "[]" replaced with your own identifying
 * information: Portions Copyright [yyyy] [name of copyright owner]
 *
 * CDDL HEADER END
 */

/*
 * Copyright 2008 Sun Microsystems, Inc.  All rights reserved.
 * Use is subject to license terms.
 */

#include "config.h"
#include "umem_base.h"
#include "vmem_base.h"
#include "umem_ptc.h"

#ifndef _WIN32
#include <unistd.h>

/*
 * The following functions are for pre- and post-fork1(2) handling.
 *
 * THE ONE TRUE LOCK ORDER.  Every lock below is acquired in this order, by
 * the fork handlers and by ordinary allocation paths alike:
 *
 *   0.  malloc_interpose.c's static_buffer_lock, then libc_ptr_lock
 *       (libumem_malloc.so only, via the weak umem_interpose_lockup();
 *       free()/realloc() take them before entering the allocator -- see
 *       the interposer paragraph below)
 *   1a. umem_ptc_list_lock (umem_ptc.c: the PTC registry; taken by
 *       umem_ptc_get()/umem_ptc_cleanup() while holding no allocator lock,
 *       and nothing takes an allocator lock while holding it -- P1.3d)
 *   1. umem_init_lock
 *   2. vmem locks (vmem_lockup(): vmem_list_lock, vmem_nosleep_lock, each
 *      arena's vm_lock, vmem_segfree_lock; then vmem_sbrk_lockup():
 *      sbrk_lock, then sbrk_faillock)
 *   3. umem_cache_lock
 *   4. umem_update_lock
 *   5. umem_flags_lock
 *   6. per umem_cache_t, in this order:
 *        a. cache_cpu[*].cc_lock          (ascending CPU index)
 *        b. depot maglist locks: cache_full.ml_lock, cache_empty.ml_lock,
 *           then cache_depot_full[i].ml_lock / cache_depot_empty[i].ml_lock
 *           (ascending stripe index)
 *        c. cache_lock                    (slab layer)
 *   7. log headers: lh_cpu[*].clh_lock (ascending), then lh_lock
 *
 * 6a before 6b before 6c is dictated by the allocation paths, so it is not
 * negotiable here:
 *
 *   - _umem_cache_alloc() takes ccp->cc_lock and then, still holding it,
 *     calls umem_depot_alloc()/umem_depot_free(), which BLOCK on ml_lock:
 *     the local-stripe pop and the global fallback both use the blocking
 *     umem_depot_pop(), and umem_depot_push() is unconditionally blocking.
 *     _umem_cache_free() and both *_batch() variants do the same.  So
 *     cc_lock is always ABOVE ml_lock.  (The trylock-based cross-CPU steal
 *     does not change this; only the remote-stripe scan is non-blocking.)
 *   - umem_depot_alloc() -> umem_depot_destroy_stale() -> umem_slab_free()
 *     takes cache_lock while cc_lock and no ml_lock are held, so cache_lock
 *     is below both.  Nothing in the allocator takes cc_lock or ml_lock
 *     while holding cache_lock -- that is the documented contract on
 *     umem_depot_alloc()/umem_depot_free().
 *
 * This is also the Solaris/illumos lineage: the original umem_lockup_cache()
 * took the per-CPU cc_locks first, then the depot lock, then cache_lock.  It
 * agrees with the hierarchy documented under "Lock Ordering" in umem.c.
 *
 * A previous version of this file acquired cache_lock -> ml_locks ->
 * cc_locks, with a comment claiming that matched normal operation.  It did
 * not: it was the exact reverse of 6a/6b, so a forking thread holding
 * ml_lock and waiting for cc_lock deadlocked against an allocating thread
 * holding cc_lock and waiting for ml_lock (ABBA).  Reproduced by
 * test/integration/test_fork_mt_load.c.
 */

static void
umem_lockup_cache(umem_cache_t *cp)
{
	int idx;
	int ncpus = cp->cache_cpu_mask + 1;

	/* See THE ONE TRUE LOCK ORDER above: 6a, then 6b, then 6c. */
	for (idx = 0; idx < ncpus; idx++)
		(void) mutex_lock(&cp->cache_cpu[idx].cc_lock);

	(void) mutex_lock(&cp->cache_full.ml_lock);
	(void) mutex_lock(&cp->cache_empty.ml_lock);
	for (idx = 0; idx < cp->cache_depot_ncpus; idx++) {
		(void) mutex_lock(&cp->cache_depot_full[idx].ml_lock);
		(void) mutex_lock(&cp->cache_depot_empty[idx].ml_lock);
	}

	(void) mutex_lock(&cp->cache_lock);
}

static void
umem_release_cache(umem_cache_t *cp)
{
	int idx;
	int ncpus = cp->cache_cpu_mask + 1;

	/* Release in reverse of acquisition order */
	(void) mutex_unlock(&cp->cache_lock);

	for (idx = cp->cache_depot_ncpus - 1; idx >= 0; idx--) {
		(void) mutex_unlock(&cp->cache_depot_empty[idx].ml_lock);
		(void) mutex_unlock(&cp->cache_depot_full[idx].ml_lock);
	}
	(void) mutex_unlock(&cp->cache_empty.ml_lock);
	(void) mutex_unlock(&cp->cache_full.ml_lock);

	for (idx = ncpus - 1; idx >= 0; idx--)
		(void) mutex_unlock(&cp->cache_cpu[idx].cc_lock);
}

static void
umem_lockup_log_header(umem_log_header_t *lhp)
{
	int idx;
	if (lhp == NULL)
		return;
	for (idx = 0; idx < umem_max_ncpus; idx++)
		(void) mutex_lock(&lhp->lh_cpu[idx].clh_lock);

	(void) mutex_lock(&lhp->lh_lock);
}

static void
umem_release_log_header(umem_log_header_t *lhp)
{
	int idx;
	if (lhp == NULL)
		return;

	(void) mutex_unlock(&lhp->lh_lock);

	for (idx = 0; idx < umem_max_ncpus; idx++)
		(void) mutex_unlock(&lhp->lh_cpu[idx].clh_lock);
}

/*
 * Interposer (libumem_malloc.so) fork participation.
 *
 * malloc_interpose.c owns two mutexes that ORDINARY free()/realloc() acquire
 * on every call: the static-buffer lock and the libc-pointer-tracking lock.
 * Neither had any fork handling, so a child could inherit either one held by a
 * thread that does not exist in the child -- and the child's very next free()
 * would block forever.
 *
 * These are weak symbols because libumem.so must keep working when
 * libumem_malloc.so is not loaded (direct-link use, no LD_PRELOAD): the
 * references then resolve to NULL and are skipped.
 *
 * ORDERING: the interposer locks are acquired BEFORE umem_init_lock and every
 * allocator lock, because free() takes them before it enters the allocator.
 * Registering them here (rather than via a second pthread_atfork inside the
 * interposer) keeps that order explicit; glibc runs prepare handlers in
 * reverse registration order, which makes a second registration fragile with
 * respect to load order.
 */
extern void umem_interpose_lockup(void) __attribute__((weak));
extern void umem_interpose_release(void) __attribute__((weak));
extern void umem_interpose_release_child(void) __attribute__((weak));

/*
 * Introspection control channel (umem_introspect.c) child-side reset.
 *
 * Weak for the same reason as the interposer hooks: the channel only exists
 * under --enable-introspect, and the reference resolves to NULL otherwise.
 *
 * The child inherits an ARMED break predicate and a satisfied pthread_once,
 * but not the server thread that would process a "continue" -- so an armed
 * child would stop on its next matching allocation with nothing able to resume
 * it.  Child-side only: the parent's predicate and server are both still
 * valid.
 */
extern void umem_introspect_fork_child(void) __attribute__((weak));

static void
umem_lockup(void)
{
	umem_cache_t *cp;

	if (umem_interpose_lockup != NULL)
		umem_interpose_lockup();

	umem_ptc_fork_lockup();			/* 1a */

	(void) mutex_lock(&umem_init_lock);
	/*
	 * If another thread is busy initializing the library, we must
	 * wait for it to complete (by calling umem_init()) before allowing
	 * the fork() to proceed.
	 */
	if (umem_ready == UMEM_READY_INITING && umem_init_thr != thr_self()) {
		(void) mutex_unlock(&umem_init_lock);
		(void) umem_init();
		(void) mutex_lock(&umem_init_lock);
	}

	vmem_lockup();
	vmem_sbrk_lockup();

	(void) mutex_lock(&umem_cache_lock);
	(void) mutex_lock(&umem_update_lock);
	(void) mutex_lock(&umem_flags_lock);

	umem_lockup_cache(&umem_null_cache);
	for (cp = umem_null_cache.cache_prev; cp != &umem_null_cache;
	    cp = cp->cache_prev)
		umem_lockup_cache(cp);

	umem_lockup_log_header(umem_transaction_log);
	umem_lockup_log_header(umem_content_log);
	umem_lockup_log_header(umem_failure_log);
	umem_lockup_log_header(umem_slab_log);

	(void) cond_broadcast(&umem_update_cv);

}

static void
umem_do_release(int as_child)
{
	umem_cache_t *cp;
	int cleanup_update = 0;

	/*
	 * Clean up the update state if we are the child process and
	 * another thread was processing updates.
	 */
	if (as_child) {
		if (umem_update_thr != thr_self()) {
			umem_update_thr = 0;
			cleanup_update = 1;
		}
		if (umem_st_update_thr != thr_self()) {
			umem_st_update_thr = 0;
			cleanup_update = 1;
		}
	}

	if (cleanup_update) {
		umem_reaping = UMEM_REAP_DONE;

		for (cp = umem_null_cache.cache_next; cp != &umem_null_cache;
		    cp = cp->cache_next) {
			if (cp->cache_uflags & UMU_NOTIFY)
				cp->cache_uflags &= ~UMU_NOTIFY;

			/*
			 * If the cache is active, we just re-add it to
			 * the update list.  This will re-do any active
			 * updates on the cache, but that won't break
			 * anything.
			 *
			 * The worst that can happen is a cache has
			 * its magazines rescaled twice, instead of once.
			 */
			if (cp->cache_uflags & UMU_ACTIVE) {
				umem_cache_t *cnext, *cprev;

				ASSERT(cp->cache_unext == NULL &&
				    cp->cache_uprev == NULL);

				cp->cache_uflags &= ~UMU_ACTIVE;
				cp->cache_unext = cnext = &umem_null_cache;
				cp->cache_uprev = cprev =
				    umem_null_cache.cache_uprev;
				cnext->cache_uprev = cp;
				cprev->cache_unext = cp;
			}
		}
	}

	umem_release_log_header(umem_slab_log);
	umem_release_log_header(umem_failure_log);
	umem_release_log_header(umem_content_log);
	umem_release_log_header(umem_transaction_log);

	for (cp = umem_null_cache.cache_next; cp != &umem_null_cache;
	    cp = cp->cache_next)
		umem_release_cache(cp);
	umem_release_cache(&umem_null_cache);

	(void) mutex_unlock(&umem_flags_lock);
	(void) mutex_unlock(&umem_update_lock);
	(void) mutex_unlock(&umem_cache_lock);

	vmem_sbrk_release();
	vmem_release();

	(void) mutex_unlock(&umem_init_lock);

	/*
	 * Released LAST, mirroring the acquisition order in umem_lockup().
	 * The child variant re-initializes rather than unlocks: the owning
	 * thread may not exist here.
	 */
	if (as_child) {
		if (umem_interpose_release_child != NULL)
			umem_interpose_release_child();
		/*
		 * Disarm the inherited introspection break predicate.  Runs
		 * after every allocator lock is released: the reset touches
		 * only the channel's own state, and doing it here keeps it off
		 * the locked path entirely.
		 */
		if (umem_introspect_fork_child != NULL)
			umem_introspect_fork_child();

		/*
		 * P1.3d: drain the PTCs of threads that did not survive the
		 * fork.  After every allocator lock is released and after the
		 * interposer/introspection child hooks have re-initialised
		 * theirs, so the drain's frees run against a fully consistent
		 * child; before the update thread is recreated below, so
		 * nothing else walks caches while the drain runs.  Also
		 * re-initialises the registry lock (its owner may be gone).
		 */
		umem_ptc_fork_release_child();

		/*
		 * Recreate the update thread (P6.9).  Threads do not survive
		 * fork(), and the block above zeroed umem_update_thr to say
		 * so; before this, nothing put it back, so a forked child's
		 * periodic maintenance -- depot reaping, slab reclaim, hash
		 * rescale, magazine resize -- was dead until the child called
		 * umem_reap() or failed an allocation.  For a pre-fork server
		 * that is every worker for its whole life.
		 *
		 * Done here, after every allocator lock has been released
		 * and the interposer/introspection child hooks have run,
		 * because umem_create_update_thread() calls pthread_create,
		 * which allocates.  Only if the parent had a thread (so a
		 * process that never initialised does not gain one here),
		 * and only if the library is up.  Failure is non-fatal:
		 * umem_reap() retries.
		 */
		if (umem_ready == UMEM_READY && cleanup_update) {
			(void) mutex_lock(&umem_update_lock);
			if (umem_update_thr == 0)
				(void) umem_create_update_thread();
			(void) mutex_unlock(&umem_update_lock);
		}
	} else {
		umem_ptc_fork_release();		/* 1a */
		if (umem_interpose_release != NULL)
			umem_interpose_release();
	}
}

static void
umem_release(void)
{
	umem_do_release(0);
}

static void
umem_release_child(void)
{
	umem_do_release(1);
}
#endif

void
umem_forkhandler_init(void)
{
#ifndef _WIN32
	/*
	 * There is no way to unregister these atfork functions,
	 * but we don't need to.  The dynamic linker and libc take
	 * care of unregistering them if/when the library is unloaded.
	 */
	(void) pthread_atfork(umem_lockup, umem_release, umem_release_child);
#endif
#if defined(__FreeBSD__)
	/*
	 * FreeBSD's libthr allocates a PTHREAD_COND_INITIALIZER condvar on its
	 * first use, with calloc().  These two are first used inside the
	 * allocator: umem_init() broadcasts umem_init_cv and the update thread
	 * waits on umem_update_cv with locks held, so that calloc() re-entered
	 * umem mid-init or under vmem's locks and could hang (2 thread probes
	 * in 120 hung with UMEM_DEBUG=guards under load, before and after
	 * v4.4.0).  Initializing them here, from the library constructor, does
	 * the allocation while nothing else is running; under LD_PRELOAD the
	 * interposer is still in BOOTSTRAP and serves it from its own tables.
	 */
	(void) pthread_cond_init(&umem_init_cv, NULL);
	(void) pthread_cond_init(&umem_update_cv, NULL);
#endif
}
