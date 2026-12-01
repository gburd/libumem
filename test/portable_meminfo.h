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
 * portable_meminfo.h -- RSS and VMA (mapping) counting for the libumem test
 * suite, across Linux, illumos/Solaris, and the BSDs.
 *
 * The suite was written against Linux /proc (/proc/self/status for VmRSS,
 * /proc/self/maps for the mapping list).  Neither exists in that form on
 * illumos: there RSS is psinfo_t.pr_rssize (KiB) in /proc/self/psinfo, and
 * the mapping list is an array of prmap_t in /proc/self/map.  getrusage()'s
 * ru_maxrss is NOT a usable fallback on illumos -- it is left 0 there
 * (verified on SunOS 5.11, 2026-10-17).  FreeBSD mounts no /proc by default;
 * there both come from sysctl (kern.proc.pid, kern.proc.vmmap), and before
 * they did test_oversize_vma read RSS as 0 and failed.  macOS has neither;
 * there RSS is task_info(MACH_TASK_BASIC_INFO).resident_size (bytes) and the
 * mappings are walked with mach_vm_region(), one call per map entry.
 * Header-only so each test picks it up without a new library object.
 *
 *   pm_rss_kb()     resident set size in KiB, or -1 if unavailable.
 *   pm_vma_count()  number of address-space mappings, or -1 if unavailable.
 */

#ifndef UMEM_TEST_PORTABLE_MEMINFO_H
#define	UMEM_TEST_PORTABLE_MEMINFO_H

#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>

#if defined(__sun) || defined(__illumos__)
#include <fcntl.h>
#include <unistd.h>
#include <procfs.h>		/* psinfo_t, prmap_t */
#elif defined(__FreeBSD__)
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>		/* struct kinfo_proc */
#include <unistd.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif

static inline long
pm_rss_kb(void)
{
#if defined(__linux__)
	FILE *f = fopen("/proc/self/status", "r");
	char line[256];
	long kb = -1;

	if (f == NULL)
		return (-1);
	while (fgets(line, sizeof (line), f) != NULL)
		if (sscanf(line, "VmRSS: %ld", &kb) == 1)
			break;
	(void) fclose(f);
	return (kb);
#elif defined(__sun) || defined(__illumos__)
	int fd = open("/proc/self/psinfo", O_RDONLY);
	psinfo_t ps;
	long kb = -1;

	if (fd < 0)
		return (-1);
	if (read(fd, &ps, sizeof (ps)) == (ssize_t)sizeof (ps))
		kb = (long)ps.pr_rssize;	/* already in KiB */
	(void) close(fd);
	return (kb);
#elif defined(__FreeBSD__)
	/* No /proc by default; kern.proc.pid gives ki_rssize in pages. */
	int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, (int)getpid() };
	struct kinfo_proc kp;
	size_t len = sizeof (kp);

	if (sysctl(mib, 4, &kp, &len, NULL, 0) != 0 || len != sizeof (kp))
		return (-1);
	return ((long)kp.ki_rssize * (getpagesize() / 1024));
#elif defined(__APPLE__)
	mach_task_basic_info_data_t info;
	mach_msg_type_number_t n = MACH_TASK_BASIC_INFO_COUNT;

	if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO,
	    (task_info_t)&info, &n) != KERN_SUCCESS)
		return (-1);
	return ((long)(info.resident_size / 1024));
#else
	return (-1);
#endif
}

static inline long
pm_vma_count(void)
{
#if defined(__linux__)
	FILE *f = fopen("/proc/self/maps", "r");
	char line[512];
	long n = 0;

	if (f == NULL)
		return (-1);
	while (fgets(line, sizeof (line), f) != NULL)
		n++;
	(void) fclose(f);
	return (n);
#elif defined(__sun) || defined(__illumos__)
	int fd = open("/proc/self/map", O_RDONLY);
	off_t sz;
	long n = -1;

	if (fd < 0)
		return (-1);
	/* /proc/self/map is an array of prmap_t, one per mapping. */
	sz = lseek(fd, 0, SEEK_END);
	if (sz >= 0)
		n = (long)(sz / (off_t)sizeof (prmap_t));
	(void) close(fd);
	return (n);
#elif defined(__FreeBSD__)
	/*
	 * kern.proc.vmmap returns packed, variable-length kinfo_vmentry
	 * records; count them by their kve_structsize.  Sized by a first call,
	 * with slack for mappings made in between.
	 */
	int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, (int)getpid() };
	size_t len = 0;
	char *buf, *p, *end;
	long n = 0;

	if (sysctl(mib, 4, NULL, &len, NULL, 0) != 0)
		return (-1);
	len = len * 4 / 3 + 4096;
	if ((buf = malloc(len)) == NULL)
		return (-1);
	if (sysctl(mib, 4, buf, &len, NULL, 0) != 0) {
		free(buf);
		return (-1);
	}
	for (p = buf, end = buf + len; p < end; n++) {
		int sz = ((struct kinfo_vmentry *)(void *)p)->kve_structsize;

		if (sz <= 0)
			break;
		p += sz;
	}
	free(buf);
	return (n);
#elif defined(__APPLE__)
	/* Each call returns the map entry at or above addr; step past it. */
	mach_vm_address_t addr = 0;
	mach_vm_size_t size = 0;
	long n = 0;

	for (;;) {
		vm_region_basic_info_data_64_t info;
		mach_msg_type_number_t cnt = VM_REGION_BASIC_INFO_COUNT_64;
		mach_port_t obj = MACH_PORT_NULL;

		if (mach_vm_region(mach_task_self(), &addr, &size,
		    VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &cnt,
		    &obj) != KERN_SUCCESS)
			break;
		n++;
		addr += size;
	}
	return (n);
#else
	return (-1);
#endif
}

#endif /* UMEM_TEST_PORTABLE_MEMINFO_H */
