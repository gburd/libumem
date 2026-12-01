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
 * test/portable_barrier.h -- pthread_barrier_* for the tests, on macOS.
 *
 * macOS's libpthread has no barriers (an optional POSIX feature).  Include
 * this after <pthread.h>; elsewhere it adds nothing.  The emulation is the
 * textbook mutex + condvar + generation count: a waiter sleeps until the
 * generation it arrived in has filled, so a thread that leaves and waits
 * again cannot be counted in the round it just left.  One waiter per round
 * gets PTHREAD_BARRIER_SERIAL_THREAD, as POSIX specifies.
 */
#ifndef UMEM_TEST_PORTABLE_BARRIER_H
#define	UMEM_TEST_PORTABLE_BARRIER_H

#if defined(__APPLE__)
#include <errno.h>
#include <pthread.h>

#define	PTHREAD_BARRIER_SERIAL_THREAD	(-1)

typedef int pthread_barrierattr_t;

typedef struct {
	pthread_mutex_t	pb_lock;
	pthread_cond_t	pb_cv;
	unsigned	pb_count;	/* waiters per round */
	unsigned	pb_waiting;	/* arrived in this round */
	unsigned long	pb_gen;		/* round number */
} pthread_barrier_t;

static inline int
pthread_barrier_init(pthread_barrier_t *b, const pthread_barrierattr_t *a,
    unsigned count)
{
	(void) a;
	if (count == 0)
		return (EINVAL);
	b->pb_count = count;
	b->pb_waiting = 0;
	b->pb_gen = 0;
	(void) pthread_mutex_init(&b->pb_lock, NULL);
	(void) pthread_cond_init(&b->pb_cv, NULL);
	return (0);
}

static inline int
pthread_barrier_destroy(pthread_barrier_t *b)
{
	(void) pthread_cond_destroy(&b->pb_cv);
	(void) pthread_mutex_destroy(&b->pb_lock);
	return (0);
}

static inline int
pthread_barrier_wait(pthread_barrier_t *b)
{
	unsigned long gen;

	(void) pthread_mutex_lock(&b->pb_lock);
	gen = b->pb_gen;
	if (++b->pb_waiting == b->pb_count) {
		b->pb_waiting = 0;
		b->pb_gen++;
		(void) pthread_cond_broadcast(&b->pb_cv);
		(void) pthread_mutex_unlock(&b->pb_lock);
		return (PTHREAD_BARRIER_SERIAL_THREAD);
	}
	while (gen == b->pb_gen)
		(void) pthread_cond_wait(&b->pb_cv, &b->pb_lock);
	(void) pthread_mutex_unlock(&b->pb_lock);
	return (0);
}
#endif /* __APPLE__ */

#endif /* UMEM_TEST_PORTABLE_BARRIER_H */
