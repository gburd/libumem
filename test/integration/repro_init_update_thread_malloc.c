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
 * Regression: a malloc() made by the update thread while umem_init() is
 * still running must not deadlock the process.
 *
 * THE DEFECT (found on FreeBSD 15.1, v4.4.0 candidate)
 *   umem_init() creates the update thread near its end, then re-takes
 *   umem_update_lock before it marks umem READY.  The new thread takes
 *   umem_update_lock itself and, with nothing to do yet, waits in
 *   pthread_cond_timedwait().  FreeBSD's libthr allocates a statically
 *   initialized condvar on its first use, with calloc(), so that wait
 *   calls malloc() with umem_update_lock held.  Under LD_PRELOAD that is
 *   the interposer's malloc(), and since v4.3.3 a thread that is not the
 *   initializer calls umem_init(), which waits on umem_init_cv for the
 *   initializer.  The initializer is waiting for umem_update_lock.
 *   Neither moves: test_aligned_contracts hung in `make check`.
 *
 * WHAT THIS DOES
 *   Under LD_PRELOAD=libumem_malloc.so, interpose two calls in this
 *   executable (they preempt libc's for calls made from libumem.so; link
 *   with -rdynamic):
 *     pthread_cond_destroy(): umem_create_update_thread() destroys its
 *       handshake condvar after the new thread has started, and then re-takes
 *       umem_update_lock.  On the initializing thread, wait there until the
 *       update thread has entered its first pthread_cond_timedwait(), so the
 *       update thread holds umem_update_lock first (bounded at 3 s).
 *     pthread_cond_timedwait(): on its first call from another thread,
 *       malloc() before forwarding, as FreeBSD's libthr does for a condvar it
 *       has not allocated yet.  Those are the two halves of the cycle.
 *   Then make the process's first allocation and require it to return.  A
 *   hang is the failure; SIGALRM bounds it.  With the ordering forced, the
 *   defect reproduces on any platform, not only where libc allocates inside
 *   its condvars.
 *
 * Exit: 0 pass, 1 the defect reproduces (hang), 77 not under the
 * preload, 99 harness.
 */

#define	_GNU_SOURCE		/* dlvsym; must precede any header */

#include "config.h"

#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Set by main() before the first allocation; read in the interposers, which
 * run on other threads, so it must not be cached. */
static volatile pthread_t main_thread;
static volatile int main_thread_set;
static volatile int timedwait_entered;	/* the update thread reached its wait */
static volatile int timedwait_malloced;	/* ...and its malloc() returned */

/* glibc's RTLD_NEXT finds the GLIBC_2.2.5 compat condvar functions, which
 * break condvars (see test_update_thread_startup.c); ask for 2.3.2. */
static void *
real_sym(const char *name)
{
	void *f = NULL;

#ifdef __GLIBC__
	f = dlvsym(RTLD_NEXT, name, "GLIBC_2.3.2");
#endif
	if (f == NULL)
		f = dlsym(RTLD_NEXT, name);
	if (f == NULL) {
		static const char msg[] = "HARNESS: cannot resolve a "
		    "pthread_cond_* symbol\n";
		(void) !write(2, msg, sizeof (msg) - 1);
		_exit(99);
	}
	return (f);
}

/*
 * The update thread's first wait.  malloc() first, as libthr's lazy condvar
 * allocation does, with umem_update_lock held by our caller.
 */
int
pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
    const struct timespec *abstime)
{
	static int (*real)(pthread_cond_t *, pthread_mutex_t *,
	    const struct timespec *);
	static volatile int done_once;

	if (!done_once && main_thread_set &&
	    !pthread_equal(pthread_self(), main_thread)) {
		void *volatile p;	/* kept: see main() */

		done_once = 1;
		timedwait_entered = 1;
		p = malloc(32);		/* libthr: calloc(1, sizeof (cond)) */
		free(p);
		timedwait_malloced = 1;
	}
	if (real == NULL)
		real = (int (*)(pthread_cond_t *, pthread_mutex_t *,
		    const struct timespec *))real_sym("pthread_cond_timedwait");
	return (real(cond, mutex, abstime));
}

/*
 * On the initializing thread, hold umem_create_update_thread() just before
 * it re-takes umem_update_lock until the update thread is in its first wait.
 */
int
pthread_cond_destroy(pthread_cond_t *cond)
{
	static int (*real)(pthread_cond_t *);
	int i;

	if (real == NULL)
		real = (int (*)(pthread_cond_t *))real_sym(
		    "pthread_cond_destroy");
	if (main_thread_set && pthread_equal(pthread_self(), main_thread)) {
		for (i = 0; i < 300 && !timedwait_entered; i++) {
			struct timespec ts = { 0, 10 * 1000 * 1000 };

			(void) nanosleep(&ts, NULL);
		}
	}
	return (real(cond));
}

static void
on_alarm(int sig)
{
	static const char msg[] =
	    "FAIL: the first allocation did not return: the update thread's "
	    "malloc() inside pthread_cond_timedwait() deadlocked umem_init()\n";

	(void) sig;
	(void) !write(2, msg, sizeof (msg) - 1);
	_exit(1);
}

int
main(void)
{
	/* volatile: an unused malloc()/free() pair is deleted at -O2. */
	void *volatile p;

	/*
	 * The driver runs this under LD_PRELOAD=libumem_malloc.so.  This
	 * program does not link libumem, so umem's "interposing" flag is
	 * found through the loader: it exists only if the preload is in.
	 * (dladdr(malloc) cannot tell: on FreeBSD it names this program's PLT.)
	 */
	main_thread = pthread_self();
	main_thread_set = 1;
	{
		int *flag = (int *)dlsym(RTLD_DEFAULT,
		    "umem_malloc_is_interposing");

		if (flag == NULL || *flag == 0) {
			printf("SKIP: not under LD_PRELOAD=libumem_malloc.so\n");
			return (77);
		}
	}

	(void) signal(SIGALRM, on_alarm);
	(void) alarm(20);

	/* The process's first allocation runs umem_init(), which starts
	 * the update thread. */
	p = malloc(64);
	(void) alarm(0);
	if (p == NULL) {
		printf("FAIL: first malloc returned NULL\n");
		return (1);
	}
	free(p);

	/* Give the update thread time to reach its first wait, if it has
	 * not already, so a pass means the path actually ran. */
	{
		struct timespec ts = { 0, 500 * 1000 * 1000 };
		(void) nanosleep(&ts, NULL);
	}
	if (!timedwait_malloced) {
		printf("SKIP: the update thread never waited in "
		    "pthread_cond_timedwait (no update thread?)\n");
		return (77);
	}
	printf("PASS: the update thread malloc'd inside its first "
	    "pthread_cond_timedwait and the first allocation returned\n");
	return (0);
}
