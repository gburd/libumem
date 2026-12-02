AUTOMAKE_OPTIONS = subdir-objects
ACLOCAL_AMFLAGS = -I m4

lib_LTLIBRARIES = libumem.la libumem_malloc.la
noinst_PROGRAMS = umem_test umem_test2 umem_test3 \
		  umem_ptc_test umem_ptc_fork_test umem_ptc_bench \
		  test/test_main test/test_debug \
		  test/test_inspect test/test_inspect_live \
		  test/unit/umem_env_helper \
		  test/unit/repro_cpu_node_oob \
		  test/unit/test_rseq_fastpath \
		  test/property/prop_ownership \
		  test/property/prop_profile \
		  test/property/prop_palloc \
		  test/bench/bench_contention \
		  test/bench/bench_affinity_vs_mutex \
		  test/integration/introspect_churn \
		  test/property/prop_alloc_free2 \
		  test/property/prop_cache \
		  test/property/prop_fragmentation \
		  test/bench/bench_main \
		  test/bench/test_bench_accounting \
		  test/bench/bench_depot_contention \
		  test/bench/bench_simd \
		  test/bench/bench_simd_threshold \
		  test/bench/bench_numa_hash \
		  test/bench/bench_profile_test \
		  test/integration/test_signals \
		  test/integration/test_oom \
		  test/integration/test_multithreaded \
		  test/integration/test_realloc_bootstrap \
		  test/integration/test_debug_features \
		  test/integration/test_threading_stress \
		  test/integration/test_fork_mt_load \
		  test/integration/test_update_thread_startup \
		  test/stress/stress_main \
		  test/stress/stress_concurrency_oracle \
		  test/stress/repro_calloc_interpose_race \
		  test/stress/repro_first_alloc_race \
		  test/integration/repro_init_update_thread_malloc \
		  test/unit/test_overflow_contracts \
		  test/unit/test_free_null \
		  test/unit/test_aligned_contracts \
		  test/unit/test_hash_partition \
		  test/unit/test_lifecycle_churn \
		  test/unit/test_hook_contracts \
		  test/unit/test_inspect_contracts \
		  test/unit/repro_reclaim_destroy \
		  test/unit/repro_reclaim_reuse \
		  test/unit/test_freelist_mangle \
		  test/bench/bench_debug_overhead \
		  test/bench/bench_cache_rseq \
		  test/bench/probe_reclaim_rss \
		  test/security/test_secure_gate_helper \
		  test/security/test_errno_preserved \
		  test/security/test_free_errno \
		  test/security/test_forged_free \
		  test/security/test_forged_span_gap \
		  test/security/test_forged_bootstrap \
		  test/security/test_reap_interval_zero \
		  test/security/test_ptc_adjacency \
		  test/security/test_ptc_slot_mangle \
		  test/security/test_mag_round_mangle \
		  test/security/test_errlog_signal \
		  test/security/test_stack_bounds \
		  test/security/test_introspect_peer_uid \
		  test/port/pal_aal_smoke \
		  tools/umem_profile_dump

# -version-info 2:0:0 (soname libumem.so.2): v4.0.0 removed the 86 umem_sm_*
# exports of the vendored sparsemap, which no libumem code called.  Removing
# interfaces is current+1, age 0.  libumem_malloc.so keeps 1:0:0 below: its
# 12 exports (malloc/free and friends) are unchanged, so every
# LD_PRELOAD=.../libumem_malloc.so.1 recipe still resolves.
libumem_la_LDFLAGS = -lpthread -lm $(NUMA_LIBS) $(SOLARIS_SOCKET_LIBS) -version-info 2:0:0

# Conditionally include stub_stand.c for Solaris/Illumos
if SOLARIS_BUILD
STUB_SOURCES = stub_stand.c
else
STUB_SOURCES =
endif

# Conditionally include FreeBSD pthread hooks
if FREEBSD_BUILD
FREEBSD_SOURCES = freebsd_pthread_hooks.c
else
FREEBSD_SOURCES =
endif

# Conditionally include rseq support
if ENABLE_RSEQ
RSEQ_SOURCES = umem_rseq.c umem_rseq.h aal/umem_rseq_x86_64.S aal/umem_rseq_aarch64.S aal/umem_rseq_riscv64.S
else
RSEQ_SOURCES =
endif

# Conditionally include NUMA topology queries (--enable-numa).  This is
# topology information only; it does not make the allocator NUMA-aware.
# See umem_numa.h for what this does and does not provide.
if ENABLE_NUMA
NUMA_SOURCES = umem_numa.c umem_numa.h umem_hash_partition.c umem_hash_partition.h
else
NUMA_SOURCES =
endif

# Per-CPU magazine caching (umem_percpu.[ch]) and HTM (umem_htm.[ch]) used
# to be wired in here behind --enable-percpu-caching / --enable-htm.  Both
# options were removed from configure.ac on 2026-09-21 and both sources are
# quarantined in attic/ (not built, not installed, not distributed).  The
# percpu flag turned a working build into a compile error; the HTM source
# list was unconditionally empty while the header advertised a speedup.
# See attic/README.md.

# Conditionally include SPARC assembly on Solaris
# The .S extension ensures the C preprocessor runs on the assembly
# (needed for #ifdef directives in the file).
if SOLARIS_BUILD
if ARCH_SPARC
SPARC_ASM_SOURCES = aal/sparc_subr_sol.S
X86_ASM_SOURCES =
else
SPARC_ASM_SOURCES =
# x86 illumos/Solaris: provide getfp()/_breakpoint() via a portable C compat
# unit (header-independent; see aal/x86_subr_compat.c).  Without these the
# LD_PRELOAD malloc interposer aborts on its first stack walk with an
# undefined 'getfp' symbol.
X86_ASM_SOURCES = aal/x86_subr_compat.c
endif
else
SPARC_ASM_SOURCES =
X86_ASM_SOURCES =
endif

# Assembly files need minimal preprocessing flags - avoid C-specific
# flags like -std=c17 that confuse the assembler.
AM_CCASFLAGS =

libumem_la_SOURCES = init_lib.c \
			atomic.h \
			pal/pal.h \
			pal/pal_concept.h \
			pal/pal_mem.h \
			pal/pal_posix.c \
			aal/aal.h \
			aal/aal_concept.h \
			umem_agent_support.c \
			umem_fail.c \
			umem_stacktrace.c \
			umem_stacktrace.h \
			umem_fork.c \
			umem_update_thread.c \
			vmem_mmap.c \
			vmem_sbrk.c \
			envvar.c \
			getpcstack.c \
			misc.c \
			misc.h \
			vmem_base.c \
			vmem_base.h \
			vmem_stand.h \
			umem.c \
			umem.h \
			umem_base.h \
			umem_impl.h \
			umem_simd.h \
			sol_compat.h \
			vmem.c \
			sys/vmem.h \
			sys/vmem_impl_user.h \
			malloc.c \
			malloc_guard.c \
			malloc_guard.h \
			umem_audit.c \
			umem_inspect.c \
			umem_inspect.h \
			umem_introspect.c \
			umem_introspect.h \
			umem_hooks.c \
			umem_hooks.h \
			umem_ptc.c \
			umem_ptc.h \
			umem_profile.c \
			umem_profile.h \
			umem_arena.c \
			umem_arena.h \
			umem_own.c \
			umem_own.h \
			$(STUB_SOURCES) \
			$(FREEBSD_SOURCES) \
			$(RSEQ_SOURCES) \
			$(NUMA_SOURCES) \
			$(SPARC_ASM_SOURCES) \
			$(X86_ASM_SOURCES)

libumem_malloc_la_SOURCES = malloc_interpose.c malloc_guard.h
libumem_malloc_la_LDFLAGS = -lpthread -ldl -R$(libdir) -version-info 1:0:0
libumem_malloc_la_LIBADD = libumem.la

# Initialize flags unconditionally to avoid += errors
#
# -fno-builtin-calloc/-malloc/-realloc/-free: these files DEFINE the
# allocator entry points, so the compiler must not rewrite calls between
# them.  Specifically, GCC's strlen pass turns an adjacent
# "p = malloc(n); memset(p, 0, n);" into "p = calloc(n, 1);", which inside
# calloc() itself is unbounded self-recursion -- observed as a 100%-CPU spin
# with zero syscalls in malloc_interpose.c's calloc().  The source also
# defends against this structurally (see calloc_zero_fill there); this flag
# is the second line of defense, not the only one.
#
# $(FP_CFLAGS) is -fno-omit-frame-pointer under --enable-frame-pointers (T9,
# configure.ac).  AM_CFLAGS precedes $(CFLAGS), so the user's CFLAGS win.
AM_CFLAGS = -fno-builtin-calloc -fno-builtin-malloc -fno-builtin-realloc \
	-fno-builtin-free $(FP_CFLAGS) $(SIMD_CFLAGS) -D_UMEM_INTERNAL
AM_CPPFLAGS =
AM_LDFLAGS =

# Add coverage flags if enabled
if ENABLE_COVERAGE
AM_CFLAGS += $(COVERAGE_CFLAGS)
AM_LDFLAGS += $(COVERAGE_LDFLAGS)
endif

# Add sanitizer flags if enabled
if ENABLE_ASAN
AM_CFLAGS += $(ASAN_CFLAGS)
AM_LDFLAGS += $(ASAN_LDFLAGS)
endif

if ENABLE_UBSAN
AM_CFLAGS += $(UBSAN_CFLAGS)
AM_LDFLAGS += $(UBSAN_LDFLAGS)
endif

if ENABLE_TSAN
AM_CFLAGS += $(TSAN_CFLAGS)
AM_LDFLAGS += $(TSAN_LDFLAGS)
endif

# Add PGO flags if enabled
if ENABLE_PGO_GENERATE
AM_CFLAGS += $(PGO_CFLAGS)
AM_LDFLAGS += $(PGO_LDFLAGS)
endif

if ENABLE_PGO_USE
AM_CFLAGS += $(PGO_CFLAGS)
AM_LDFLAGS += $(PGO_LDFLAGS)
endif

umem_test_SOURCES = umem_test.c
umem_test_LDADD = libumem.la

umem_test2_SOURCES = umem_test2.c
umem_test2_LDADD = libumem.la libumem_malloc.la
umem_test2_LDFLAGS = -lpthread

umem_test3_SOURCES = umem_test3.c
umem_test3_LDADD = libumem.la libumem_malloc.la

umem_ptc_test_SOURCES = umem_ptc_test.c
umem_ptc_test_LDADD = libumem.la libumem_malloc.la
umem_ptc_test_LDFLAGS = -pthread

umem_ptc_fork_test_SOURCES = umem_ptc_fork_test.c
umem_ptc_fork_test_LDADD = libumem.la libumem_malloc.la
umem_ptc_fork_test_LDFLAGS = -pthread

umem_ptc_bench_SOURCES = umem_ptc_bench.c
umem_ptc_bench_LDADD = libumem.la
umem_ptc_bench_LDFLAGS = -pthread

# New test suite - unified runner with all unit tests
test_test_main_SOURCES = test/test_main.c test/munit.c \
			 test/unit/test_umem_alloc.c \
			 test/unit/test_umem_advanced.c \
			 test/unit/test_umem_cache.c \
			 test/unit/test_umem_align.c \
			 test/unit/test_umem_debug.c \
			 test/unit/test_vmem.c \
			 test/unit/test_vmem_sbrk.c \
			 test/unit/test_umem_hooks.c \
			 test/unit/test_error_paths.c \
			 test/unit/test_rare_flags.c \
			 test/unit/test_boundary_conditions.c \
			 test/unit/test_umem_audit.c \
			 test/unit/test_malloc.c \
			 test/unit/test_envvar.c \
			 test/unit/test_umem_fail.c \
			 test/unit/test_overflow_fixes.c \
			 test/unit/test_magazine_tune.c \
			 test/unit/test_cache_consistency.c \
			 test/unit/test_umem_stats.c \
			 test/unit/test_depot_consistency.c \
			 test/unit/test_sbo.c \
			 test/unit/test_arena.c \
			 test/unit/test_umem_own.c \
			 test/unit/test_coverage.c \
			 test/unit/test_reclaim.c \
			 test/unit/test_stacktrace.c \
			 test/unit/test_profile.c
test_test_main_LDADD = libumem.la
test_test_main_LDFLAGS = -pthread -lm
test_test_main_CPPFLAGS = -I$(srcdir)/test \
	-DUMEM_ENV_HELPER='"$(abs_builddir)/test/unit/.libs/umem_env_helper"' \
	-DUMEM_RECLAIM_DESTROY_HELPER='"$(abs_builddir)/test/unit/.libs/repro_reclaim_destroy"' \
	-DUMEM_RECLAIM_REUSE_HELPER='"$(abs_builddir)/test/unit/.libs/repro_reclaim_reuse"'

# P1.4 / P1.5 regressions: cache destroy with retained empty slabs, and
# reclaimed-slab reuse (hash+guards buftags, multi-page non-hash freelists,
# unlocked slab_state publication).  Exec helpers because the interesting
# cases need UMEM_DEBUG / UMEM_OPTIONS, which umem reads once at init.  They
# reach into allocator internals (slab_state, cache_slabsize), so they
# include umem_base.h and need -I$(srcdir) plus the sys/ headers.
test_unit_repro_reclaim_destroy_SOURCES = test/unit/repro_reclaim_destroy.c
test_unit_repro_reclaim_destroy_LDADD = libumem.la
test_unit_repro_reclaim_destroy_LDFLAGS = -pthread
test_unit_repro_reclaim_destroy_CPPFLAGS = -I$(srcdir)

test_unit_repro_reclaim_reuse_SOURCES = test/unit/repro_reclaim_reuse.c
test_unit_repro_reclaim_reuse_LDADD = libumem.la
test_unit_repro_reclaim_reuse_LDFLAGS = -pthread
test_unit_repro_reclaim_reuse_CPPFLAGS = -I$(srcdir)

# P5.4 regression: the slab freelist link inside a freed user buffer must not
# be usable as an arbitrary-address primitive.  Reaches cache_bufctl and
# cache_flags to place the write exactly where an overflow would, so it needs
# umem_base.h and -I$(srcdir).  Fails when the library is built with
# -DUMEM_NO_LINK_MANGLE, which is the control arm.
test_unit_test_freelist_mangle_SOURCES = test/unit/test_freelist_mangle.c
test_unit_test_freelist_mangle_LDADD = libumem.la
test_unit_test_freelist_mangle_LDFLAGS = -pthread
test_unit_test_freelist_mangle_CPPFLAGS = -I$(srcdir)

# --- v2.1.0 additive test/tool targets (exec-helper harness, property
# --- tests, benchmark contention driver, umemctl live-inspection CLI) ---
test_unit_umem_env_helper_SOURCES = test/unit/umem_env_helper.c
test_unit_umem_env_helper_LDADD = libumem.la
test_unit_umem_env_helper_LDFLAGS = -pthread -lm
test_unit_umem_env_helper_CPPFLAGS = -I$(srcdir)

test_unit_repro_cpu_node_oob_SOURCES = test/unit/repro_cpu_node_oob.c
test_unit_repro_cpu_node_oob_LDADD = libumem.la
test_unit_repro_cpu_node_oob_LDFLAGS = -pthread
test_unit_repro_cpu_node_oob_CPPFLAGS = -I$(srcdir)

test_unit_test_rseq_fastpath_SOURCES = test/unit/test_rseq_fastpath.c
test_unit_test_rseq_fastpath_LDADD = libumem.la
test_unit_test_rseq_fastpath_LDFLAGS = -pthread
test_unit_test_rseq_fastpath_CPPFLAGS = -I$(srcdir)

# PAL/AAL port smoke test: references every required PAL and AAL symbol so a
# port that forgot one fails to LINK (the C analogue of snmalloc's Concept
# compile error; docs/design/PAL.md, validation E).  Links libumem.la for the
# umem_pal_* symbols and the arch frame walk.  In TESTS: a broken port
# contract must fail the gate, not pass silently.
test_port_pal_aal_smoke_SOURCES = test/port/pal_aal_smoke.c
test_port_pal_aal_smoke_LDADD = libumem.la
test_port_pal_aal_smoke_LDFLAGS = -pthread
test_port_pal_aal_smoke_CPPFLAGS = -I$(srcdir)

test_property_prop_ownership_SOURCES = test/property/prop_ownership.c test/qc.c
test_property_prop_ownership_LDADD = libumem.la
test_property_prop_ownership_LDFLAGS = -pthread -lm
test_property_prop_ownership_CPPFLAGS = -I$(srcdir)


test_property_prop_profile_SOURCES = test/property/prop_profile.c test/qc.c
test_property_prop_profile_LDADD = libumem.la
test_property_prop_profile_LDFLAGS = -pthread -lm
test_property_prop_profile_CPPFLAGS = -I$(srcdir)

test_property_prop_palloc_SOURCES = test/property/prop_palloc.c test/qc.c
test_property_prop_palloc_LDADD = libumem.la
test_property_prop_palloc_LDFLAGS = -pthread -lm $(RT_LIBS)
test_property_prop_palloc_CPPFLAGS = -I$(srcdir)

test_bench_bench_contention_SOURCES = test/bench/bench_contention.c \
				test/bench/bench_framework.c \
				test/bench/allocators.c test/tdigest.c
test_bench_bench_contention_LDADD = libumem.la
test_bench_bench_contention_LDFLAGS = -pthread -lm
test_bench_bench_contention_CPPFLAGS = -I$(srcdir)

test_bench_bench_affinity_vs_mutex_SOURCES = test/bench/bench_affinity_vs_mutex.c
test_bench_bench_affinity_vs_mutex_LDFLAGS = -pthread

# introspect_churn: long-running workload to drive umemctl (G1-G4 tests).
test_integration_introspect_churn_SOURCES = test/integration/introspect_churn.c
test_integration_introspect_churn_LDADD = libumem.la
test_integration_introspect_churn_LDFLAGS = -pthread
test_integration_introspect_churn_CPPFLAGS = -I$(srcdir)

# Phase 3 item 5 (clause B5): a fork child must not inherit an armed break
# predicate -- it has no server thread to resume it.  Reports SKIP (77) when
# built without --enable-introspect, since then there is no predicate to
# inherit.  Driven by test/debugger/test_introspect_contracts.sh, which
# provides UMEM_INTROSPECT_SOCK and the timeout that makes a hang a failure.
noinst_PROGRAMS += test/integration/test_introspect_fork
test_integration_test_introspect_fork_SOURCES = \
	test/integration/test_introspect_fork.c
test_integration_test_introspect_fork_LDADD = libumem.la
test_integration_test_introspect_fork_LDFLAGS = -pthread
test_integration_test_introspect_fork_CPPFLAGS = -I$(srcdir)

# Tool runtime pass (docs/reviews/2026-09-26-tool-review.md): a multi-thread
# live target that holds and frees a known set across size classes, including
# > 64 KiB and oversize, driven by the test/debugger/test_tool_*.sh regressions.
noinst_PROGRAMS += test/debugger/tool_target test/debugger/test_event_cb
test_debugger_tool_target_SOURCES = test/debugger/tool_target.c
test_debugger_tool_target_LDADD = libumem.la
test_debugger_tool_target_LDFLAGS = -pthread
test_debugger_tool_target_CPPFLAGS = -I$(srcdir)
test_debugger_test_event_cb_SOURCES = test/debugger/test_event_cb.c
test_debugger_test_event_cb_LDADD = libumem.la
test_debugger_test_event_cb_CPPFLAGS = -I$(srcdir)

# umemctl: live-process inspection CLI. Pure AF_UNIX socket client, no
# libumem linkage; connects to a process running introspect=1.
tools_umemctl_SOURCES = tools/umemctl.c
# illumos: the AF_UNIX control-channel client needs libsocket/libnsl
# (empty on Linux/glibc, where socket() is in libc).
tools_umemctl_LDADD = $(SOLARIS_SOCKET_LIBS)

test_test_debug_SOURCES = test/test_debug.c
test_test_debug_LDADD = libumem.la
test_test_debug_LDFLAGS = -pthread

# Property-based tests
test_property_prop_alloc_free2_SOURCES = test/property/prop_alloc_free2.c test/qc.c
test_property_prop_alloc_free2_LDADD = libumem.la libumem_malloc.la
test_property_prop_alloc_free2_LDFLAGS = -pthread

test_property_prop_cache_SOURCES = test/property/prop_cache.c test/qc.c
test_property_prop_cache_LDADD = libumem.la libumem_malloc.la
test_property_prop_cache_LDFLAGS = -pthread

test_property_prop_fragmentation_SOURCES = test/property/prop_fragmentation.c test/qc.c
test_property_prop_fragmentation_LDADD = libumem.la libumem_malloc.la
test_property_prop_fragmentation_LDFLAGS = -pthread

# Benchmarks
test_bench_bench_main_SOURCES = test/bench/bench_main.c test/bench/bench_framework.c \
				test/bench/allocators.c test/tdigest.c
test_bench_bench_main_LDADD = libumem.la
test_bench_bench_main_LDFLAGS = -pthread -lm

# P2.1/P2.2 regressions: the benchmark harness's own accounting.  These are
# measurement defects, so the check is on the harness, not the allocator -- it
# uses a mock malloc/free allocator and asserts the arithmetic (total-vs-
# per-thread budget, the work floor, live-bytes-means-live-bytes, peak RSS
# paired with the live bytes it was sampled with, no ratio for workloads that
# hold no live set, honest thread counts).  Fast and deterministic, so it is
# in TESTS.
test_bench_test_bench_accounting_SOURCES = test/bench/test_bench_accounting.c \
				test/bench/bench_framework.c test/tdigest.c
test_bench_test_bench_accounting_LDADD =
test_bench_test_bench_accounting_LDFLAGS = -pthread -lm

test_bench_bench_depot_contention_SOURCES = test/bench/bench_depot_contention.c test/tdigest.c
test_bench_bench_depot_contention_LDADD = libumem.la
test_bench_bench_depot_contention_LDFLAGS = -pthread -lm

test_bench_bench_simd_SOURCES = test/bench/bench_simd.c
test_bench_bench_simd_LDADD =
test_bench_bench_simd_LDFLAGS = -lm

test_bench_bench_simd_threshold_SOURCES = test/bench/bench_simd_threshold.c
test_bench_bench_simd_threshold_LDADD =
test_bench_bench_simd_threshold_LDFLAGS = -lm

test_bench_bench_numa_hash_SOURCES = test/bench/bench_numa_hash.c umem_hash_partition.c
test_bench_bench_numa_hash_CPPFLAGS = -I$(srcdir)
test_bench_bench_numa_hash_LDADD =
test_bench_bench_numa_hash_LDFLAGS = -pthread -lm $(NUMA_LIBS)

test_bench_bench_profile_test_SOURCES = test/bench/bench_profile_test.c
test_bench_bench_profile_test_LDADD = libumem.la
test_bench_bench_profile_test_LDFLAGS = -pthread -lm

# Integration tests
test_integration_test_multithreaded_SOURCES = test/integration/test_multithreaded.c test/munit.c
test_integration_test_multithreaded_LDADD = libumem.la
test_integration_test_multithreaded_LDFLAGS = -pthread
test_integration_test_multithreaded_CPPFLAGS = -I$(srcdir)/test

test_integration_test_signals_SOURCES = test/integration/test_signals.c test/munit.c
test_integration_test_signals_LDADD = libumem.la
test_integration_test_signals_LDFLAGS = -pthread
test_integration_test_signals_CPPFLAGS = -I$(srcdir)/test

test_integration_test_oom_SOURCES = test/integration/test_oom.c test/munit.c
test_integration_test_oom_LDADD = libumem.la
test_integration_test_oom_LDFLAGS = -pthread
test_integration_test_oom_CPPFLAGS = -I$(srcdir)/test

test_integration_test_realloc_bootstrap_SOURCES = test/integration/test_realloc_bootstrap.c test/munit.c
test_integration_test_realloc_bootstrap_LDADD = libumem.la libumem_malloc.la
test_integration_test_realloc_bootstrap_LDFLAGS = -pthread
test_integration_test_realloc_bootstrap_CPPFLAGS = -I$(srcdir)/test

test_integration_test_debug_features_SOURCES = test/integration/test_debug_features.c test/munit.c
test_integration_test_debug_features_LDADD = libumem.la libumem_malloc.la
test_integration_test_debug_features_LDFLAGS = -pthread
test_integration_test_debug_features_CPPFLAGS = -I$(srcdir)/test

test_integration_test_threading_stress_SOURCES = test/integration/test_threading_stress.c test/munit.c
test_integration_test_threading_stress_LDADD = libumem.la libumem_malloc.la
test_integration_test_threading_stress_LDFLAGS = -pthread
test_integration_test_threading_stress_CPPFLAGS = -I$(srcdir)/test

# P1.2 regression: multithreaded fork under allocation load (fork lock order).
test_integration_test_fork_mt_load_SOURCES = test/integration/test_fork_mt_load.c
test_integration_test_fork_mt_load_LDADD = libumem.la
test_integration_test_fork_mt_load_LDFLAGS = -pthread

# P1.3a regression: a thread must return ALL its PTC-cached objects on exit.
noinst_PROGRAMS += test/integration/test_ptc_thread_exit_drain
test_integration_test_ptc_thread_exit_drain_SOURCES = \
	test/integration/test_ptc_thread_exit_drain.c
test_integration_test_ptc_thread_exit_drain_LDADD = libumem.la
test_integration_test_ptc_thread_exit_drain_LDFLAGS = -pthread
test_integration_test_ptc_thread_exit_drain_CPPFLAGS = -I$(srcdir)

# O6 regression: a FULL per-thread magazine held at thread exit must reach the
# depot full list whole (umem_ptc_mag_flush_all used to pass cache_empty, so it
# was drained one _umem_cache_free per round).  Exact oracle: walks the depot
# lists for the exiting thread's shell.  In TESTS.
noinst_PROGRAMS += test/integration/test_ptc_exit_full_mag
test_integration_test_ptc_exit_full_mag_SOURCES = \
	test/integration/test_ptc_exit_full_mag.c
test_integration_test_ptc_exit_full_mag_LDADD = libumem.la
test_integration_test_ptc_exit_full_mag_LDFLAGS = -pthread
test_integration_test_ptc_exit_full_mag_CPPFLAGS = -I$(srcdir)

# ...and the exact-oracle variant.  The plain test above compares outstanding
# buffer counts between a PTC-on and a PTC-off arm, which works but sits on top
# of ordinary magazine/depot/slab retention: when an unrelated change reduced
# the CONTROL arm's retention, the comparison tightened and the test straddled
# its own margin while the behaviour under test had not changed (observed 5/29
# vs 1/15).  This variant links a libumem with -DUMEM_PTC_RESIZE_PROBE and
# counts objects still sitting in a PTC bin at the instant the PTC is freed --
# nonzero pre-fix, exactly zero post-fix, with no statistical coupling.
noinst_PROGRAMS += test/integration/test_ptc_thread_exit_drain_probe
test_integration_test_ptc_thread_exit_drain_probe_SOURCES = \
	test/integration/test_ptc_thread_exit_drain.c
test_integration_test_ptc_thread_exit_drain_probe_LDADD = libumem_ptcprobe.la
test_integration_test_ptc_thread_exit_drain_probe_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_ptc_thread_exit_drain_probe_CPPFLAGS = \
	-I$(srcdir) -DUMEM_PTC_RESIZE_PROBE

# P1.3d: a fork child drains the PTCs of threads that did not survive fork().
# Probe build only: the ledgers it reads exist nowhere else.
noinst_PROGRAMS += test/integration/test_fork_ptc_drain_probe
test_integration_test_fork_ptc_drain_probe_SOURCES = \
	test/integration/test_fork_ptc_drain.c
test_integration_test_fork_ptc_drain_probe_LDADD = libumem_ptcprobe.la
test_integration_test_fork_ptc_drain_probe_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_fork_ptc_drain_probe_CPPFLAGS = \
	-I$(srcdir) -DUMEM_PTC_RESIZE_PROBE
test_integration_test_fork_mt_load_CPPFLAGS = -I$(srcdir)

# P1.3b regression: a PTC magazine must never be used with a capacity that is
# not its own.  Needs many threads and a real magazine resize, so it is run
# explicitly rather than from TESTS (see the header comment in the source).
#
# Two builds, because a clean run of the plain one proves nothing: the window is
# ~20ns wide and a cache resizes at most once per process, so chance does not
# open it (measured: 0 hits in 67M samples across 96 threads on a 192-vCPU box,
# against a build with the defect present).  The _probe variant links against a
# libumem built with -DUMEM_PTC_RESIZE_PROBE, which widens that one window on
# request; the DEFAULT library has no trace of it.
noinst_PROGRAMS += test/stress/repro_ptc_resize_capacity
test_stress_repro_ptc_resize_capacity_SOURCES = \
	test/stress/repro_ptc_resize_capacity.c
test_stress_repro_ptc_resize_capacity_LDADD = libumem.la
test_stress_repro_ptc_resize_capacity_LDFLAGS = -pthread
test_stress_repro_ptc_resize_capacity_CPPFLAGS = -I$(srcdir)

# Programs linked against these static probe archives carry
# $(WEAK_HOOK_LDFLAGS): see configure.ac (Darwin's ld64 and weak hooks).
noinst_LTLIBRARIES = libumem_ptcprobe.la
libumem_ptcprobe_la_SOURCES = $(libumem_la_SOURCES)
libumem_ptcprobe_la_CPPFLAGS = $(AM_CPPFLAGS) -DUMEM_PTC_RESIZE_PROBE -DUMEM_PTC_TRIM_PROBE
libumem_ptcprobe_la_CFLAGS = $(AM_CFLAGS)
libumem_ptcprobe_la_LDFLAGS = $(libumem_la_LDFLAGS)

noinst_PROGRAMS += test/stress/repro_ptc_resize_capacity_probe
test_stress_repro_ptc_resize_capacity_probe_SOURCES = \
	test/stress/repro_ptc_resize_capacity.c
test_stress_repro_ptc_resize_capacity_probe_LDADD = libumem_ptcprobe.la
test_stress_repro_ptc_resize_capacity_probe_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_stress_repro_ptc_resize_capacity_probe_CPPFLAGS = \
	-I$(srcdir) -DUMEM_PTC_RESIZE_PROBE

# P1.3c regression: a magtype change must not discard populated magazines.
# Two builds, for the same reason as P1.3b above: the _probe variant links a
# libumem with -DUMEM_PTC_RESIZE_PROBE, which counts objects still inside a
# magazine at the instant its shell is freed -- an exact oracle.  The plain
# variant has only the statistical outstanding-buffer comparison, which has been
# seen to straddle its own margin.
noinst_PROGRAMS += test/integration/test_ptc_resize_no_loss
test_integration_test_ptc_resize_no_loss_SOURCES = \
	test/integration/test_ptc_resize_no_loss.c
test_integration_test_ptc_resize_no_loss_LDADD = libumem.la
test_integration_test_ptc_resize_no_loss_LDFLAGS = -pthread
test_integration_test_ptc_resize_no_loss_CPPFLAGS = -I$(srcdir)

noinst_PROGRAMS += test/integration/test_ptc_resize_no_loss_probe
test_integration_test_ptc_resize_no_loss_probe_SOURCES = \
	test/integration/test_ptc_resize_no_loss.c
test_integration_test_ptc_resize_no_loss_probe_LDADD = libumem_ptcprobe.la
test_integration_test_ptc_resize_no_loss_probe_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_ptc_resize_no_loss_probe_CPPFLAGS = \
	-I$(srcdir) -DUMEM_PTC_RESIZE_PROBE

# O9: findleaks must not report rseq-resident buffers as outstanding.  Driven
# by test/integration/test_findleaks_rseq.sh, which runs the SAME program in
# two library builds and compares cached_skipped: the default (rseq
# subtraction compiled in) minus the norseqsub build (only the rseq
# subtraction block compiled out, -DUMEM_FINDLEAKS_NO_RSEQ_SUBTRACT) is the
# count of rseq-resident buffers, isolated from the depot/per-CPU subtraction
# present in both builds.  The default library is byte-identical; the knob
# touches nothing else.
noinst_PROGRAMS += test/integration/test_findleaks_rseq
test_integration_test_findleaks_rseq_SOURCES = \
	test/integration/test_findleaks_rseq.c
test_integration_test_findleaks_rseq_LDADD = libumem.la
test_integration_test_findleaks_rseq_LDFLAGS = -pthread
test_integration_test_findleaks_rseq_CPPFLAGS = -I$(srcdir)

noinst_LTLIBRARIES += libumem_norseqsub.la
libumem_norseqsub_la_SOURCES = $(libumem_la_SOURCES)
libumem_norseqsub_la_CPPFLAGS = $(AM_CPPFLAGS) -DUMEM_FINDLEAKS_NO_RSEQ_SUBTRACT
libumem_norseqsub_la_CFLAGS = $(AM_CFLAGS)
libumem_norseqsub_la_LDFLAGS = $(libumem_la_LDFLAGS)

noinst_PROGRAMS += test/integration/test_findleaks_rseq_norseqsub
test_integration_test_findleaks_rseq_norseqsub_SOURCES = \
	test/integration/test_findleaks_rseq.c
test_integration_test_findleaks_rseq_norseqsub_LDADD = libumem_norseqsub.la
test_integration_test_findleaks_rseq_norseqsub_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_findleaks_rseq_norseqsub_CPPFLAGS = \
	-I$(srcdir) -DUMEM_FINDLEAKS_NO_RSEQ_SUBTRACT

# P1.6 regression: update-thread startup handshake.  -rdynamic so the
# executable's pthread_cond_wait interposer preempts libc's for calls made
# from libumem.so (see the comment at the top of the test).
test_integration_test_update_thread_startup_SOURCES = \
	test/integration/test_update_thread_startup.c
test_integration_test_update_thread_startup_LDADD = libumem.la
test_integration_test_update_thread_startup_LDFLAGS = -pthread -rdynamic
test_integration_test_update_thread_startup_CPPFLAGS = -I$(srcdir)

# Stress test (long-running, use -d 10 for quick CI)
test_stress_stress_main_SOURCES = test/stress/stress_main.c
test_stress_stress_main_LDADD = libumem.la
test_stress_stress_main_LDFLAGS = -pthread

# rseq repros.  BUILT ONLY UNDER --enable-rseq: unlike
# test/unit/test_rseq_fastpath.c and test/bench/bench_cache_rseq.c, neither
# of these two has a UMEM_RSEQ_AVAILABLE guard, and both use
# umem_rseq_cache_t and the umem_rseq_* entry points directly.  Listed
# unconditionally, they made `./configure --disable-rseq && make` fail to
# build -- invisible on any host with linux/rseq.h, since rseq is
# auto-detected on there.  Confirmed pre-existing:
# docs/results/2026-09-21-make-check-flaky-inspect-e2e.log.
if ENABLE_RSEQ
noinst_PROGRAMS += test/stress/repro_rseq_trailing_store \
		   test/stress/repro_naive_reload_race \
		   test/stress/repro_reload_commit_safe \
		   test/stress/repro_reload_commit_abort \
		   test/stress/repro_rseq_reload_alias \
		   test/stress/repro_rseq_resize_leak \
		   test/stress/probe_rseq_armed \
		   test/stress/probe_rseq_prodcons \
		   test/stress/probe_rseq_batch \
		   test/stress/probe_norseq
endif

test_stress_repro_rseq_trailing_store_SOURCES = test/stress/repro_rseq_trailing_store.c
test_stress_repro_rseq_trailing_store_LDADD = libumem.la
test_stress_repro_rseq_trailing_store_LDFLAGS = -pthread
test_stress_repro_rseq_trailing_store_CPPFLAGS = -I$(srcdir)

test_stress_repro_naive_reload_race_SOURCES = test/stress/repro_naive_reload_race.c
test_stress_repro_naive_reload_race_LDADD = libumem.la
test_stress_repro_naive_reload_race_LDFLAGS = -pthread
test_stress_repro_naive_reload_race_CPPFLAGS = -I$(srcdir)

test_stress_repro_reload_commit_safe_SOURCES = test/stress/repro_reload_commit_safe.c
test_stress_repro_reload_commit_safe_LDADD = libumem.la
test_stress_repro_reload_commit_safe_LDFLAGS = -pthread
test_stress_repro_reload_commit_safe_CPPFLAGS = -I$(srcdir)

test_stress_repro_reload_commit_abort_SOURCES = test/stress/repro_reload_commit_abort.c
test_stress_repro_reload_commit_abort_LDADD = libumem.la
test_stress_repro_reload_commit_abort_LDFLAGS = -pthread
test_stress_repro_reload_commit_abort_CPPFLAGS = -I$(srcdir)

test_stress_repro_rseq_reload_alias_SOURCES = test/stress/repro_rseq_reload_alias.c
test_stress_repro_rseq_reload_alias_LDADD = libumem.la
test_stress_repro_rseq_reload_alias_LDFLAGS = -pthread
test_stress_repro_rseq_reload_alias_CPPFLAGS = -I$(srcdir)

test_stress_repro_rseq_resize_leak_SOURCES = test/stress/repro_rseq_resize_leak.c
test_stress_repro_rseq_resize_leak_LDADD = libumem.la
test_stress_repro_rseq_resize_leak_LDFLAGS = -pthread
test_stress_repro_rseq_resize_leak_CPPFLAGS = -I$(srcdir)

test_stress_probe_rseq_armed_SOURCES = test/stress/probe_rseq_armed.c
test_stress_probe_rseq_armed_LDADD = libumem.la
test_stress_probe_rseq_armed_LDFLAGS = -pthread
test_stress_probe_rseq_armed_CPPFLAGS = -I$(srcdir)

test_stress_probe_rseq_prodcons_SOURCES = test/stress/probe_rseq_prodcons.c
test_stress_probe_rseq_prodcons_LDADD = libumem.la
test_stress_probe_rseq_prodcons_LDFLAGS = -pthread
test_stress_probe_rseq_prodcons_CPPFLAGS = -I$(srcdir)

test_stress_probe_rseq_batch_SOURCES = test/stress/probe_rseq_batch.c
test_stress_probe_rseq_batch_LDADD = libumem.la
test_stress_probe_rseq_batch_LDFLAGS = -pthread
test_stress_probe_rseq_batch_CPPFLAGS = -I$(srcdir)

test_stress_probe_norseq_SOURCES = test/stress/probe_norseq.c
test_stress_probe_norseq_LDADD = libumem.la
test_stress_probe_norseq_CPPFLAGS = -I$(srcdir)

# Interposer fork participation (P1.2 cross-file follow-up).  Links only
# libumem.la; it is meant to be run under LD_PRELOAD=libumem_malloc.so and
# reports automake SKIP (77) when it is not, since without the interposer
# there is nothing of ours in front of malloc to test.
noinst_PROGRAMS += test/stress/repro_interpose_fork
test_stress_repro_interpose_fork_SOURCES = test/stress/repro_interpose_fork.c
test_stress_repro_interpose_fork_LDADD = libumem.la
test_stress_repro_interpose_fork_LDFLAGS = -pthread
test_stress_repro_interpose_fork_CPPFLAGS = -I$(srcdir)

# Interposer free() scaling (Phase 8).  Same LD_PRELOAD-only contract as the
# fork test above; driven from interpose_regress.sh so it gates in make check.
noinst_PROGRAMS += test/stress/repro_interpose_free_scaling
test_stress_repro_interpose_free_scaling_SOURCES = \
	test/stress/repro_interpose_free_scaling.c
test_stress_repro_interpose_free_scaling_LDADD = libumem.la
test_stress_repro_interpose_free_scaling_LDFLAGS = -pthread
test_stress_repro_interpose_free_scaling_CPPFLAGS = -I$(srcdir)

# Interposer per-call cost relative to the API (P8.3): preload/API >= 0.90 at
# t=8, bounded against a null control.  Same LD_PRELOAD-only contract; driven
# from interpose_regress.sh.
noinst_PROGRAMS += test/stress/repro_interpose_free_ratio
test_stress_repro_interpose_free_ratio_SOURCES = \
	test/stress/repro_interpose_free_ratio.c
test_stress_repro_interpose_free_ratio_LDADD = libumem.la
test_stress_repro_interpose_free_ratio_LDFLAGS = -pthread
test_stress_repro_interpose_free_ratio_CPPFLAGS = -I$(srcdir)

test_stress_stress_concurrency_oracle_SOURCES = test/stress/stress_concurrency_oracle.c
test_stress_stress_concurrency_oracle_LDADD = libumem.la
test_stress_stress_concurrency_oracle_LDFLAGS = -pthread

# P1.1 regression: interposer calloc storage ownership under concurrency.
# Deliberately NOT linked against libumem_malloc.la -- it must be run under
# LD_PRELOAD (see test/stress/interpose_regress.sh), and it doubles as its own
# control when run against the platform allocator.
test_stress_repro_calloc_interpose_race_SOURCES = \
	test/stress/repro_calloc_interpose_race.c
test_stress_repro_calloc_interpose_race_LDFLAGS = -pthread

# Threads racing the process's first allocations must all be served by umem.
# Same LD_PRELOAD-only contract as above; driven by test_first_alloc_race.sh.
test_stress_repro_first_alloc_race_SOURCES = \
	test/stress/repro_first_alloc_race.c
test_stress_repro_first_alloc_race_LDFLAGS = -pthread

# The update thread allocating while umem_init() runs must not deadlock it.
# Not linked against libumem (see the file); -rdynamic so its pthread_cond_*
# interposers preempt libc's for calls made from libumem.so.  Driven by
# test_init_update_thread_malloc.sh.
test_integration_repro_init_update_thread_malloc_SOURCES = \
	test/integration/repro_init_update_thread_malloc.c
test_integration_repro_init_update_thread_malloc_LDFLAGS = -pthread -rdynamic

# P1.7(a,b) regression: checked arithmetic in the arena and bootstrap paths.
test_unit_test_overflow_contracts_SOURCES = test/unit/test_overflow_contracts.c
test_unit_test_overflow_contracts_LDADD = libumem.la
test_unit_test_overflow_contracts_CPPFLAGS = -I$(srcdir)

# P1.8 regression: umem_free(NULL, n) and umem_cache_free(cp, NULL) are no-ops
# (they put NULL on a free list; the next allocation returned it).
test_unit_test_free_null_SOURCES = test/unit/test_free_null.c
test_unit_test_free_null_LDADD = libumem.la
test_unit_test_free_null_CPPFLAGS = -I$(srcdir)

# P1.7(c,e) regression: aligned-allocation and realloc-ownership contracts.
# Like the calloc race, run both with and without LD_PRELOAD.
test_unit_test_aligned_contracts_SOURCES = test/unit/test_aligned_contracts.c
test_unit_test_aligned_contracts_CPPFLAGS = -I$(srcdir)

# P2.7 lifecycle coverage: thread churn, cache create/destroy churn, and
# cross-thread free, at a small deterministic scale for `make check`.  The
# stress-scale runs and the cases that need a controlled environment
# (LD_PRELOAD, UMEM_OPTIONS) are in test/stress/lifecycle_stress.sh, which
# reuses test_fork_mt_load and repro_reclaim_reuse rather than duplicating
# them.
test_unit_test_lifecycle_churn_SOURCES = test/unit/test_lifecycle_churn.c
test_unit_test_lifecycle_churn_LDADD = libumem.la
test_unit_test_lifecycle_churn_LDFLAGS = -pthread
test_unit_test_lifecycle_churn_CPPFLAGS = -I$(srcdir)

# Phase 3 item 3: umem_hooks.h concurrency contract (unregister drains
# in-flight callbacks; callbacks may re-enter the API; nonzero walk callback
# stops the walk).
test_unit_test_hook_contracts_SOURCES = test/unit/test_hook_contracts.c
test_unit_test_hook_contracts_LDADD = libumem.la
test_unit_test_hook_contracts_LDFLAGS = -pthread
test_unit_test_hook_contracts_CPPFLAGS = -I$(srcdir)

# Phase 3 items 1/2/7: umem_inspect cache-lifetime and snapshot contracts
# (inspection concurrent with cache destroy churn; walker callbacks may
# allocate; whatis distinguishes CACHED from held).
test_unit_test_inspect_contracts_SOURCES = test/unit/test_inspect_contracts.c
test_unit_test_inspect_contracts_LDADD = libumem.la
test_unit_test_inspect_contracts_LDFLAGS = -pthread
test_unit_test_inspect_contracts_CPPFLAGS = -I$(srcdir)

# P4 regression: weighted hash partitioning (umem_hash_partition.c).
# Compiles the unit directly rather than linking libumem, because
# umem_hash_partition.c is only part of the library under --enable-numa;
# this test must still run in a default build.  Not in TESTS for the same
# reason as the P1.2/P1.6 regressions -- see the comment above TESTS.
test_unit_test_hash_partition_SOURCES = test/unit/test_hash_partition.c \
	umem_hash_partition.c umem_hash_partition.h
test_unit_test_hash_partition_CPPFLAGS = -I$(srcdir)
test_unit_test_hash_partition_LDADD =

# Slab-sizing floor (the ~5GB heap-ceiling fix).  Checks the floor applies at a
# 4K quantum AND is a no-op at a 64K quantum -- the illumos case, simulated with
# a caller-supplied arena -- so a Linux-only change cannot silently alter illumos
# slab sizes without failing here on x86_64 CI first.
noinst_PROGRAMS += test/unit/test_slab_floor
test_unit_test_slab_floor_SOURCES = test/unit/test_slab_floor.c
test_unit_test_slab_floor_LDADD = libumem.la
test_unit_test_slab_floor_CPPFLAGS = -I$(srcdir)

# UMEM_SLAB_MEMBER's range vs the slab's actual chunks (same wide bound as T6).
noinst_PROGRAMS += test/unit/test_slab_member
test_unit_test_slab_member_SOURCES = test/unit/test_slab_member.c
test_unit_test_slab_member_LDADD = libumem.la
test_unit_test_slab_member_CPPFLAGS = -I$(srcdir)

# The consequence of the same bound on the free path: an interior free was
# accepted, so a live buffer could be handed out twice (080ef6f).
noinst_PROGRAMS += test/unit/test_slab_interior_free
test_unit_test_slab_interior_free_SOURCES = test/unit/test_slab_interior_free.c
test_unit_test_slab_interior_free_LDADD = libumem.la
test_unit_test_slab_interior_free_CPPFLAGS = -I$(srcdir)
test_unit_test_hash_partition_LDFLAGS = -lm

# P2.2/P2.5 diagnostic: why does umem_alloc return NULL under the 192-thread
# fragmentation workload when glibc malloc does not?  Reads umem/vmem state,
# modifies no allocator code.  Not in TESTS (it is a diagnostic that wants a
# high-core box and several GB, not a gate).
noinst_PROGRAMS += test/bench/probe_alloc_failure
test_bench_probe_alloc_failure_SOURCES = test/bench/probe_alloc_failure.c
test_bench_probe_alloc_failure_LDADD = libumem.la
test_bench_probe_alloc_failure_LDFLAGS = -pthread
test_bench_probe_alloc_failure_CPPFLAGS = -I$(srcdir)

# Debug overhead benchmark
test_bench_bench_debug_overhead_SOURCES = test/bench/bench_debug_overhead.c
test_bench_bench_debug_overhead_LDADD = libumem.la
test_bench_bench_debug_overhead_LDFLAGS = -pthread

# Slab-reclamation retention/RSS observation (P1.4/P1.5).  Reports RSS and
# per-arena retained bytes at fixed points in one sequence; it is an
# observation, not a benchmark, and makes no throughput claim.
test_bench_probe_reclaim_rss_SOURCES = test/bench/probe_reclaim_rss.c
test_bench_probe_reclaim_rss_LDADD = libumem.la
test_bench_probe_reclaim_rss_LDFLAGS = -pthread
test_bench_probe_reclaim_rss_CPPFLAGS = -I$(srcdir)

# Cache RSEQ benchmark
test_bench_bench_cache_rseq_SOURCES = test/bench/bench_cache_rseq.c test/tdigest.c
test_bench_bench_cache_rseq_LDADD = libumem.la
test_bench_bench_cache_rseq_LDFLAGS = -pthread -lm

tools_umem_profile_dump_SOURCES = tools/umem_profile_dump.c
tools_umem_profile_dump_LDADD =
tools_umem_profile_dump_LDFLAGS = -lm

# Install the runtime introspection CLIs on PATH.  tools/umem is a compiled
# C program (was a bash wrapper); umem_dump_reader remains a python script.
#
# umemctl is installed rather than noinst: README.md and docs document it as
# a command users run against their own processes, and a documented command
# that only exists in the build tree is not a command.
bin_PROGRAMS = tools/umem tools/umemctl
tools_umem_SOURCES = tools/umem.c
bin_SCRIPTS = tools/umem_dump_reader

# Pull the gdb / lldb scripts and the umem(1) entry point into the dist
# tarball.
debuggerdir = $(pkgdatadir)/debugger
dbg_gdbdir = $(debuggerdir)/gdb
dbg_lldbdir = $(debuggerdir)/lldb
dbg_gdb_DATA = tools/gdb/umem_gdb.py
dbg_lldb_DATA = tools/lldb/umem_lldb.py

man1_MANS = umem.1
# libumem.3 is the entry point: `man libumem` used to fail outright, because
# no page NAMEd itself libumem.  It is a map to the other pages, not a
# duplicate of them.
man3_MANS = libumem.3 umem_alloc.3 umem_cache_create.3 umem_debug.3 \
	umem_inspect.3 umem_hooks.3
man7_MANS = umem_debugging.7
EXTRA_DIST = COPYRIGHT OPENSOLARIS.LICENSE umem.spec Doxyfile \
	$(man1_MANS) $(man3_MANS) $(man7_MANS) \
	scripts/run-coverage.sh scripts/run-sanitizers.sh \
	test/stress/lifecycle_stress.sh \
	test/stress/oracle_null_shim.c \
	tools/gdb/umem_gdb.py tools/lldb/umem_lldb.py \
	tools/umem_dump_reader \
	tools/DEBUGGING.md \
	examples/palloc_integration.c examples/README.md \
	examples/umem_palloc.c examples/umem_palloc.h \
	attic/README.md \
	test/install/external_consumer.c \
	test/qc.c test/qc.h test/munit.c test/munit.h \
	test/tdigest.c test/tdigest.h \
	test/portable_meminfo.h test/portable_barrier.h \
	test/bench/bench_framework.c test/bench/bench_framework.h test/bench/allocators.c \
	test/bench/test_bench_accounting.c \
	test/bench/bench_profile_test.c test/bench/expected_profile.txt \
	test/bench/verify_profile.sh \
	test/property/prop_alloc_free.c \
	test/limits/limits.h test/limits/run_all.sh test/limits/README.md

# Installed headers.  Every header listed here must be compilable by an
# external consumer with nothing but the install prefix on its include
# path -- no "config.h", no umem_impl.h, no other uninstalled header.
# test/install/external_consumer.c is the check; see the install-check
# target at the bottom of this file.
#
# Deliberately NOT installed, because they include "config.h" (which is a
# build artifact and is not installed) and/or umem_impl.h (private):
#   umem_rseq.h, umem_numa.h, umem_impl.h, umem_base.h, vmem_base.h
# They used to be installed under --enable-rseq / --enable-numa, which
# produced an install whose own headers did not compile.
nobase_include_HEADERS = umem.h sys/vmem.h umem_hooks.h \
	umem_arena.h umem_own.h \
	umem_profile.h umem_stacktrace.h umem_inspect.h

# Test suite -- DELIBERATELY SMALL.  `make check` is a smoke suite, not the
# comprehensive one, and anything that quotes it as evidence should say so.
#
# test/test_main (the several-hundred-assertion unit suite) is excluded: it
# is run explicitly as `test/test_main --no-fork`.  Historically this was
# attributed to a pthread_create -> malloc -> pthread_getspecific deadlock
# under malloc interposition, documented in a PTHREAD_LIMITATION.md that no
# longer exists in the tree; the interposer has since been reworked (it now
# hands off to umem proper once initialization completes), so that
# attribution is stale.  Whether test_main can safely join TESTS has not
# been re-tested -- do not assume either way without running it.
TESTS = umem_test umem_test2 umem_test3 umem_ptc_fork_test test/test_debug \
	test/port/pal_aal_smoke \
	test/debugger/test_inspect_e2e.sh test/debugger/test_lldb_e2e.sh \
	test/debugger/test_introspect_contracts.sh \
	test/stress/oracle_fast.sh

# Phase 1 regressions (docs/plans/2026-09-21-production-readiness.md).
#
# NOTE: this block previously ended with a trailing backslash.  GNU make
# continues a COMMENT across backslash-newline, so it silently swallowed the
# next two lines and dropped test_overflow_contracts and interpose_regress.sh
# out of TESTS entirely -- `make check` then reported a green 8/8 while two
# committed regressions never ran.  Never end a comment line here with a
# backslash.
#
# Run explicitly rather than from TESTS (long-running, or need a controlled
# environment):
#   test/integration/test_fork_mt_load            (P1.2 fork lock order)
#   test/integration/test_update_thread_startup   (P1.6 startup handshake)
#   test/stress/repro_interpose_fork              (interposer fork handling)
#   test/stress/repro_ptc_resize_capacity         (P1.3b capacity/resize race)
#   test/integration/test_ptc_resize_no_loss      (P1.3c populated discard)
TESTS += test/unit/test_overflow_contracts \
	test/unit/test_free_null \
	test/unit/test_aligned_contracts \
	test/unit/test_hash_partition \
	test/unit/test_slab_floor \
	test/unit/test_slab_member \
	test/unit/test_slab_interior_free \
	test/unit/test_hook_contracts \
	test/unit/test_inspect_contracts \
	test/stress/interpose_regress.sh \
	test/stress/test_first_alloc_race.sh \
	test/integration/test_init_update_thread_malloc.sh \
	test/stress/oracle_control.sh \
	test/stress/test_norseq.sh \
	test/unit/test_lifecycle_churn \
	test/unit/test_freelist_mangle \
	test/bench/test_bench_accounting \
	test/bench/test_bench_missing_alloc.sh \
	test/bench/check_budget.sh \
	test/integration/test_ptc_thread_exit_drain_probe \
	test/integration/test_fork_ptc_drain_probe \
	test/integration/test_ptc_resize_no_loss_probe \
	test/integration/test_heap_ceiling \
	test/integration/test_heap_ceiling_512.sh \
	test/integration/test_reclaim_returns.sh \
	test/integration/test_fork_child_reclaim.sh \
	test/integration/test_cpu_hint_spread \
	test/integration/test_sbrk_foreign_brk \
	test/integration/test_span_table_coalesce \
	test/integration/test_heap_grow_walk \
	test/integration/test_ptc_footprint \
	test/integration/test_ptc_freeonly_trim \
	test/integration/test_ptc_mag_primed \
	test/integration/test_depot_empty_scan \
	test/integration/test_cache_footprint \
	test/integration/test_oversize_vma.sh \
	test/integration/test_first_alloc_small_stack.sh

# O9 driver runs the default + norseqsub helper programs and compares.
TESTS += test/integration/test_findleaks_rseq.sh

# Phase 5 security regressions (P5.1, P5.2, P5.3, P5.5, P5.6, P5.7, P5.8,
# P5.9).  Each demonstrates the exposure it closes and fails against v3.0.0 --
# see the header comment in each file for the pre-fix behaviour.  They are in
# TESTS, not run-by-hand: a hardening fix whose regression nobody runs is not a
# fix (AGENTS.md 7a).
#
# test_introspect_sock_path.sh and test_introspect_peer_uid SKIP (77) without
# --enable-introspect -- there is no control channel to attack in a default
# build.  test_forged_free and test_stack_bounds.sh run in every build.
TESTS += test/security/test_no_path_exec.sh \
	test/security/test_secure_env_gate.sh \
	test/security/test_writer_nofollow.sh \
	test/security/test_errno_preserved \
	test/security/test_errno_preserved_sbrk.sh \
	test/security/test_free_errno \
	test/security/test_forged_free \
	test/security/test_forged_span_gap \
	test/security/test_forged_bootstrap \
	test/security/test_reap_interval_zero.sh \
	test/security/test_ptc_adjacency \
	test/security/test_ptc_slot_mangle \
	test/security/test_mag_round_mangle \
	test/integration/test_ptc_exit_full_mag \
	test/security/test_errlog_signal.sh \
	test/security/test_abort_option.sh \
	test/security/test_audit_reentry.sh \
	test/security/test_stack_bounds.sh \
	test/security/test_introspect_sock_path.sh \
	test/security/test_introspect_peer_uid

# Tool-review regressions (docs/reviews/2026-09-26-tool-review.md,
# "Regressions (XFAIL)").  Exit 0 fixed, 1 finding reproduces, 77 SKIP,
# 99 ERROR (positive control failed).  Every XFAIL_TESTS entry is an OPEN
# finding: when one is fixed its test XPASSes, which fails `make check` until
# the entry is removed here.  XFAIL_TESTS must be empty before a release
# claims the tools work.  T2/T7 SKIP without --enable-introspect.  One entry
# per line: a trailing comment on a backslash-continued line would swallow
# the rest of the list (see the NOTE above the Phase 1 block).
TESTS += test/debugger/test_tool_T1_event_cb.sh \
	test/debugger/test_tool_T2_monitor.sh \
	test/debugger/test_tool_T7_learn_noaudit.sh \
	test/debugger/test_tool_T10_walk_log.sh \
	test/debugger/test_tool_T12_rearm.sh \
	test/debugger/test_tool_T13_gdb_error_code.sh \
	test/debugger/test_tool_T14_lldb_status.sh \
	test/debugger/test_tool_T3_whatis_oversize.sh \
	test/debugger/test_tool_T6_whatis_colour.sh \
	test/debugger/test_tool_T1_gdb_break.sh \
	test/debugger/test_tool_T8_break_ptc.sh \
	test/debugger/test_tool_T9_leak_stack.sh

# XFAIL_TESTS: empty.  Every tool finding (T1-T14) is fixed; a new finding
# adds its regression here until the fix lands.
XFAIL_TESTS =

# P5.8: forges a malloc header and asserts free() refuses it without mutating
# anything.  Links BOTH libraries: the forgery must travel the interposer's
# free() -> interpose_owner_of() -> process_free() path, which is the one an
# LD_PRELOAD'd process uses.
test_security_test_forged_free_SOURCES = test/security/test_forged_free.c
test_security_test_forged_free_LDADD = libumem.la libumem_malloc.la
test_security_test_forged_free_CPPFLAGS = -I$(srcdir)

# P7.4: forges a malloc header in the address GAP between two heap spans --
# inside the [vmem_heap_lo,vmem_heap_hi) hull but owned by no span -- and
# asserts free() refuses it (pre-fix the convex hull accepts it, the address
# lands on a per-thread bin, and a later malloc() returns it).  Same two-
# library link as test_forged_free, for the LD_PRELOAD free() path.  Reads the
# published hull bounds, so it links libumem directly.
test_security_test_forged_span_gap_SOURCES = test/security/test_forged_span_gap.c
test_security_test_forged_span_gap_LDADD = libumem.la libumem_malloc.la
test_security_test_forged_span_gap_CPPFLAGS = -I$(srcdir)

# P5.10: a forged BOOTSTRAP_MAGIC header must not make free() munmap the
# caller's page.  Same two-library link for the same reason.
test_security_test_forged_bootstrap_SOURCES = test/security/test_forged_bootstrap.c
test_security_test_forged_bootstrap_LDADD = libumem.la libumem_malloc.la
test_security_test_forged_bootstrap_CPPFLAGS = -I$(srcdir)

# P5.11: reap_interval=0 must not make the update thread spin.
test_security_test_reap_interval_zero_SOURCES = test/security/test_reap_interval_zero.c
test_security_test_reap_interval_zero_LDADD = libumem.la
test_security_test_reap_interval_zero_CPPFLAGS = -I$(srcdir)

# P5.12: no user buffer adjacent to a per-thread cache struct.
test_security_test_ptc_adjacency_SOURCES = test/security/test_ptc_adjacency.c
test_security_test_ptc_adjacency_LDADD = libumem.la
test_security_test_ptc_adjacency_LDFLAGS = -pthread
test_security_test_ptc_adjacency_CPPFLAGS = -I$(srcdir)

# P5.13: an overwritten PTC bin slot must not yield the chosen address.
# Control arm: build the library with -DUMEM_NO_LINK_MANGLE; this then FAILS.
test_security_test_ptc_slot_mangle_SOURCES = test/security/test_ptc_slot_mangle.c
test_security_test_ptc_slot_mangle_LDADD = libumem.la
test_security_test_ptc_slot_mangle_CPPFLAGS = -I$(srcdir)

# P5.13b: an overwritten per-thread magazine round must not yield the chosen
# address.  Control arm: build the library with -DUMEM_NO_LINK_MANGLE; this
# then FAILS (allocator returns the live buffer).
test_security_test_mag_round_mangle_SOURCES = test/security/test_mag_round_mangle.c
test_security_test_mag_round_mangle_LDADD = libumem.la
test_security_test_mag_round_mangle_CPPFLAGS = -I$(srcdir)

# Error log vs signal handler: must not deadlock.  Both libraries: the free()
# in the handler is the interposer's, with umem_abort = 0.
test_security_test_errlog_signal_SOURCES = test/security/test_errlog_signal.c
test_security_test_errlog_signal_LDADD = libumem.la libumem_malloc.la
test_security_test_errlog_signal_CPPFLAGS = -I$(srcdir)

# P5.9: needs frame pointers in the TEST (it corrupts its own frame) and a real
# pthread stack it allocates itself.  -fno-omit-frame-pointer is on the test,
# not the library: the library's own walk is what is under test, and arm B
# deliberately compiles one caller without a frame pointer.
# P5.9: calls getpcstack() directly from a frame-pointer-having caller -- see
# the long note in the test's header.  Driving it through umem_alloc() does NOT
# reach the walk: the library is built -O2 without -fno-omit-frame-pointer, so
# a walk starting inside the allocator stops after ~2 frames (measured: depth 2
# through umem_alloc, 7 from an fp-having caller) and the first version of this
# test passed with the fix reverted.
#
# -fno-omit-frame-pointer only.  NOT -O0: automake puts $(CFLAGS) AFTER these
# flags, and CFLAGS carries -O2, so any -O here is overridden and merely looks
# like it is doing something.  The test is therefore written to be correct at
# -O2 -- it poisons a frame that has already stopped executing rather than its
# own live frame; see the walk_with_frame_aimed_at comment for why the naive
# version SEGVs at -O2 even with the fix in place.
test_security_test_stack_bounds_SOURCES = test/security/test_stack_bounds.c
test_security_test_stack_bounds_LDADD = libumem.la
test_security_test_stack_bounds_LDFLAGS = -pthread
test_security_test_stack_bounds_CPPFLAGS = -I$(srcdir)
test_security_test_stack_bounds_CFLAGS = $(AM_CFLAGS) -fno-omit-frame-pointer

# P5.7: tests the peer-authorization decision directly.  A real setuid target
# is not creatable inside `make check` (it needs root, and would leave a setuid
# binary in the build tree), which the test says in its own header.
test_security_test_introspect_peer_uid_SOURCES = \
	test/security/test_introspect_peer_uid.c
test_security_test_introspect_peer_uid_LDADD = libumem.la
test_security_test_introspect_peer_uid_CPPFLAGS = -I$(srcdir)

# P5.2/P5.3 need a fresh process per probe (UMEM_OPTIONS is read once, from a
# constructor), and they reach misc.c's umem_secure_mode_force, so the helper
# links against the library rather than being a script.
test_security_test_secure_gate_helper_SOURCES = \
	test/security/test_secure_gate_helper.c
test_security_test_secure_gate_helper_LDADD = libumem.la
test_security_test_secure_gate_helper_CPPFLAGS = -I$(srcdir)

test_security_test_errno_preserved_SOURCES = test/security/test_errno_preserved.c
test_security_test_errno_preserved_LDADD = libumem.la
test_security_test_errno_preserved_CPPFLAGS = -I$(srcdir)

# free() leaves errno alone on every layout, through both the interposer's
# free() and umem_malloc_free(), on two threads (P8.3 changed the mechanism).
test_security_test_free_errno_SOURCES = test/security/test_free_errno.c
test_security_test_free_errno_LDADD = libumem.la libumem_malloc.la
test_security_test_free_errno_LDFLAGS = -pthread
test_security_test_free_errno_CPPFLAGS = -I$(srcdir)

# The heap-ceiling regression (docs/results/2026-09-22-umem-heap-ceiling-vma.md)
# allocates past the old ~5GB vm.max_map_count ceiling.  It SKIPs (77) when the
# kernel's limit has been raised far above the default, since then it cannot
# distinguish the fix from a permissive kernel.
noinst_PROGRAMS += test/integration/test_heap_ceiling

# P6.8: freed slab memory must come back without umem_reap().
noinst_PROGRAMS += test/integration/test_reclaim_returns
test_integration_test_reclaim_returns_SOURCES = test/integration/test_reclaim_returns.c
test_integration_test_reclaim_returns_LDADD = libumem.la
test_integration_test_reclaim_returns_CPPFLAGS = -I$(srcdir)

# P6.9: forked children must recreate the update thread.
noinst_PROGRAMS += test/integration/test_fork_child_reclaim
test_integration_test_fork_child_reclaim_SOURCES = test/integration/test_fork_child_reclaim.c
test_integration_test_fork_child_reclaim_LDADD = libumem.la
test_integration_test_fork_child_reclaim_CPPFLAGS = -I$(srcdir)

# P8.2: threads must spread across per-CPU caches (the CPU hint was
# pthread_self() & mask == 0 for every thread).
noinst_PROGRAMS += test/integration/test_cpu_hint_spread
test_integration_test_cpu_hint_spread_SOURCES = test/integration/test_cpu_hint_spread.c
test_integration_test_cpu_hint_spread_LDADD = libumem.la
test_integration_test_cpu_hint_spread_CPPFLAGS = -I$(srcdir)

# The sbrk heap must grow under libc's break lock on illumos (another
# thread's sbrk() used to land inside umem's heap growth).
noinst_PROGRAMS += test/integration/test_sbrk_foreign_brk
test_integration_test_sbrk_foreign_brk_SOURCES = test/integration/test_sbrk_foreign_brk.c
test_integration_test_sbrk_foreign_brk_LDADD = libumem.la
test_integration_test_sbrk_foreign_brk_LDFLAGS = -pthread

# P7.4's span table holds one entry per run of adjacent heap spans, and stays
# exact when a span inside a run is returned.
noinst_PROGRAMS += test/integration/test_span_table_coalesce
test_integration_test_span_table_coalesce_SOURCES = test/integration/test_span_table_coalesce.c
test_integration_test_span_table_coalesce_LDADD = libumem.la
test_integration_test_span_table_coalesce_CPPFLAGS = -I$(srcdir)
noinst_PROGRAMS += test/integration/test_heap_grow_walk
test_integration_test_heap_grow_walk_SOURCES = test/integration/test_heap_grow_walk.c
test_integration_test_heap_grow_walk_LDADD = libumem.la
test_integration_test_heap_grow_walk_CPPFLAGS = -I$(srcdir)

# P6.3: per-thread cache struct <= 12 KB, and thread exit hands each bin back
# in ONE lock-taking call (not one cc_lock per object).  The hand-off count is
# an exact ledger in the probe build, so this links libumem_ptcprobe.la.
noinst_PROGRAMS += test/integration/test_ptc_footprint
test_integration_test_ptc_footprint_SOURCES = test/integration/test_ptc_footprint.c
test_integration_test_ptc_footprint_LDADD = libumem_ptcprobe.la
test_integration_test_ptc_footprint_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_ptc_footprint_CPPFLAGS = -I$(srcdir) -DUMEM_PTC_RESIZE_PROBE

noinst_PROGRAMS += test/integration/test_ptc_freeonly_trim
test_integration_test_ptc_freeonly_trim_SOURCES = test/integration/test_ptc_freeonly_trim.c
test_integration_test_ptc_freeonly_trim_LDADD = libumem_ptcprobe.la
test_integration_test_ptc_freeonly_trim_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_ptc_freeonly_trim_CPPFLAGS = -I$(srcdir) -DUMEM_PTC_TRIM_PROBE

# P8.6: the per-thread magazines behind the PTC bins must hold objects.  The
# probe build counts depot trylock attempts from the PTC paths; unprimed, that
# is one per object past the bin.
noinst_PROGRAMS += test/integration/test_ptc_mag_primed
test_integration_test_ptc_mag_primed_SOURCES = test/integration/test_ptc_mag_primed.c
test_integration_test_ptc_mag_primed_LDADD = libumem_ptcprobe.la
test_integration_test_ptc_mag_primed_LDFLAGS = $(WEAK_HOOK_LDFLAGS)
test_integration_test_ptc_mag_primed_CPPFLAGS = -I$(srcdir) -DUMEM_PTC_RESIZE_PROBE

# P8.5: a depot steal scan must not lock a stripe whose list is empty.  The
# probe build counts pops that acquired a stripe lock and read a NULL head.
noinst_PROGRAMS += test/integration/test_depot_empty_scan
test_integration_test_depot_empty_scan_SOURCES = test/integration/test_depot_empty_scan.c
test_integration_test_depot_empty_scan_LDADD = libumem_ptcprobe.la
test_integration_test_depot_empty_scan_LDFLAGS = -pthread $(WEAK_HOOK_LDFLAGS)
test_integration_test_depot_empty_scan_CPPFLAGS = -I$(srcdir) -DUMEM_PTC_RESIZE_PROBE

# Bare alloc-N-then-free-N loop for t=1 questions (bench_main's own histogram
# and clock are 70 % of its cycles at t=1).  Instrument, never in TESTS.
noinst_PROGRAMS += test/bench/bench_pairs
test_bench_bench_pairs_SOURCES = test/bench/bench_pairs.c
test_bench_bench_pairs_LDADD = libumem.la
test_bench_bench_pairs_LDFLAGS = -pthread
test_bench_bench_pairs_CPPFLAGS = -I$(srcdir)

# P7.4: cost of classifying a NON-owned free().  Links the interposer so
# free() is umem_malloc_free(); reads vmem_heap_lo/hi + MALLOC_MAGIC to build
# the in-hull no-span (position-D) target.  Instrument, never in TESTS.
noinst_PROGRAMS += test/bench/bench_foreign_free
test_bench_bench_foreign_free_SOURCES = test/bench/bench_foreign_free.c
test_bench_bench_foreign_free_LDADD = libumem.la libumem_malloc.la
test_bench_bench_foreign_free_LDFLAGS = -pthread
test_bench_bench_foreign_free_CPPFLAGS = -I$(srcdir)

# P6.4: per-cache footprint and VMAs left behind by destroy.
noinst_PROGRAMS += test/integration/test_cache_footprint
test_integration_test_cache_footprint_SOURCES = test/integration/test_cache_footprint.c
test_integration_test_cache_footprint_LDADD = libumem.la
test_integration_test_cache_footprint_CPPFLAGS = -I$(srcdir)

# P6.2: freed oversize objects must not cost a VMA each.
noinst_PROGRAMS += test/integration/test_oversize_vma
test_integration_test_oversize_vma_SOURCES = test/integration/test_oversize_vma.c
test_integration_test_oversize_vma_LDADD = libumem.la
test_integration_test_oversize_vma_CPPFLAGS = -I$(srcdir)

# First allocation (umem_init) on a small-stack thread must not crash; the
# .sh runs it via the API and under LD_PRELOAD.
noinst_PROGRAMS += test/integration/test_first_alloc_small_stack
test_integration_test_first_alloc_small_stack_SOURCES = test/integration/test_first_alloc_small_stack.c
test_integration_test_first_alloc_small_stack_LDADD = libumem.la
test_integration_test_first_alloc_small_stack_LDFLAGS = -pthread
test_integration_test_first_alloc_small_stack_CPPFLAGS = -I$(srcdir)

test_integration_test_heap_ceiling_SOURCES = \
	test/integration/test_heap_ceiling.c
test_integration_test_heap_ceiling_LDADD = libumem.la
test_integration_test_heap_ceiling_CPPFLAGS = -I$(srcdir)

# Measurement instrument, not a test: VMAs / RSS for a fixed workload.  The
# before/after numbers for the ceiling fix and the small-heap RSS check come
# from this.  Never in TESTS.
noinst_PROGRAMS += test/integration/heap_density
test_integration_heap_density_SOURCES = test/integration/heap_density.c
test_integration_heap_density_LDADD = libumem.la
test_integration_heap_density_CPPFLAGS = -I$(srcdir)

# Phase 6 hard-limit probes (docs/plans/2026-09-21-production-readiness.md,
# "Hard limits").  Measurement instruments, slow and memory-hungry, NEVER in
# TESTS.  Each is built twice from one source: <probe> against the libumem API
# and <probe>_glibc as a plain libc binary (-DLIM_GLIBC), so the glibc
# comparison is the same program.  probe_caches is umem-only (no libc
# equivalent).  See test/limits/run_all.sh.
LIMITS_CPPFLAGS = -I$(srcdir) -I$(srcdir)/test/limits
noinst_PROGRAMS += test/limits/probe_objcount test/limits/probe_objcount_glibc \
	test/limits/probe_objsize test/limits/probe_objsize_glibc \
	test/limits/probe_threads test/limits/probe_threads_glibc \
	test/limits/probe_caches \
	test/limits/probe_fork test/limits/probe_fork_glibc \
	test/limits/probe_rlimit test/limits/probe_rlimit_glibc \
	test/limits/probe_reclaim test/limits/probe_reclaim_glibc
test_limits_probe_objcount_SOURCES = test/limits/probe_objcount.c
test_limits_probe_objcount_LDADD = libumem.la
test_limits_probe_objcount_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_objcount_glibc_SOURCES = test/limits/probe_objcount.c
test_limits_probe_objcount_glibc_CPPFLAGS = $(LIMITS_CPPFLAGS) -DLIM_GLIBC
test_limits_probe_objsize_SOURCES = test/limits/probe_objsize.c
test_limits_probe_objsize_LDADD = libumem.la
test_limits_probe_objsize_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_objsize_glibc_SOURCES = test/limits/probe_objsize.c
test_limits_probe_objsize_glibc_CPPFLAGS = $(LIMITS_CPPFLAGS) -DLIM_GLIBC
test_limits_probe_threads_SOURCES = test/limits/probe_threads.c
test_limits_probe_threads_LDADD = libumem.la
test_limits_probe_threads_LDFLAGS = -pthread
test_limits_probe_threads_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_threads_glibc_SOURCES = test/limits/probe_threads.c
test_limits_probe_threads_glibc_LDFLAGS = -pthread
test_limits_probe_threads_glibc_CPPFLAGS = $(LIMITS_CPPFLAGS) -DLIM_GLIBC
test_limits_probe_caches_SOURCES = test/limits/probe_caches.c
test_limits_probe_caches_LDADD = libumem.la
test_limits_probe_caches_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_fork_SOURCES = test/limits/probe_fork.c
test_limits_probe_fork_LDADD = libumem.la
test_limits_probe_fork_LDFLAGS = -pthread
test_limits_probe_fork_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_fork_glibc_SOURCES = test/limits/probe_fork.c
test_limits_probe_fork_glibc_LDFLAGS = -pthread
test_limits_probe_fork_glibc_CPPFLAGS = $(LIMITS_CPPFLAGS) -DLIM_GLIBC
test_limits_probe_rlimit_SOURCES = test/limits/probe_rlimit.c
test_limits_probe_rlimit_LDADD = libumem.la
test_limits_probe_rlimit_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_rlimit_glibc_SOURCES = test/limits/probe_rlimit.c
test_limits_probe_rlimit_glibc_CPPFLAGS = $(LIMITS_CPPFLAGS) -DLIM_GLIBC
test_limits_probe_reclaim_SOURCES = test/limits/probe_reclaim.c
test_limits_probe_reclaim_LDADD = libumem.la
test_limits_probe_reclaim_CPPFLAGS = $(LIMITS_CPPFLAGS)
test_limits_probe_reclaim_glibc_SOURCES = test/limits/probe_reclaim.c
test_limits_probe_reclaim_glibc_CPPFLAGS = $(LIMITS_CPPFLAGS) -DLIM_GLIBC

# NOTE which PTC variants are gated above: the _probe ones, which use exact
# in-library counters (objects still in a bin when the PTC is freed; objects
# still in a magazine when its shell is freed).  The plain variants compare
# outstanding-buffer counts against a PTC-off control arm, which sits on top of
# ordinary magazine/depot/slab retention and has been observed to straddle its
# own margin when an unrelated change altered the CONTROL arm rather than the
# behaviour under test.  Keep those buildable and run them by hand; do not gate
# on a statistic when an exact count is available.

TEST_EXTENSIONS = .sh
# The .sh tests are '#!/usr/bin/env bash' scripts using bash-only syntax, and
# they are shipped executable.
#
# This must NOT be $(SHELL): that is /bin/sh, which is dash on
# Debian/Ubuntu, where the scripts' bash-only constructs fail for reasons
# that have nothing to do with the allocator.
#
# Nor can it be empty.  An empty compiler makes automake invoke the script
# itself and rely on the kernel honouring '#!/usr/bin/env bash' -- which
# FAILS CLOSED in a sandboxed build, because /usr/bin/env does not exist
# there.  Measured in a Nix builder: all four .sh entries in TESTS exited
# 127 in 0s, before running a line of their own logic, while the five C
# tests passed.  That is what made `make check` look like it "hangs" under
# Nix; it does not hang, it cannot start.
#
# So use the absolute bash that configure found (AC_PATH_PROG in
# configure.ac).  If bash is genuinely absent UMEM_BASH is empty and this
# degrades to the old shebang behaviour rather than breaking the build.
SH_LOG_COMPILER = $(UMEM_BASH)

test_test_inspect_SOURCES = test/test_inspect.c
test_test_inspect_LDADD = libumem.la

test_test_inspect_live_SOURCES = test/test_inspect_live.c
test_test_inspect_live_LDADD = libumem.la

dist_noinst_SCRIPTS = test/debugger/test_inspect_e2e.sh \
	test/security/test_abort_option.sh \
	test/security/test_audit_reentry.sh \
	test/security/test_reap_interval_zero.sh \
	test/security/test_errlog_signal.sh \
	test/security/test_errno_preserved_sbrk.sh \
	test/integration/test_heap_ceiling_512.sh \
	test/integration/test_reclaim_returns.sh \
	test/integration/test_fork_child_reclaim.sh \
	test/integration/test_oversize_vma.sh \
	test/integration/test_first_alloc_small_stack.sh \
	test/integration/test_findleaks_rseq.sh \
	test/bench/test_bench_missing_alloc.sh \
	test/debugger/test_lldb_e2e.sh \
	test/debugger/test_introspect_contracts.sh \
	test/stress/oracle_fast.sh \
	test/stress/oracle_control.sh \
	test/stress/test_norseq.sh \
	test/bench/check_budget.sh \
	test/stress/interpose_regress.sh \
	test/stress/test_first_alloc_race.sh \
	test/integration/test_init_update_thread_malloc.sh \
	test/security/test_no_path_exec.sh \
	test/security/test_secure_env_gate.sh \
	test/security/test_writer_nofollow.sh \
	test/security/test_stack_bounds.sh \
	test/security/test_introspect_sock_path.sh \
	test/debugger/tool_common.sh \
	test/debugger/test_tool_T1_event_cb.sh \
	test/debugger/test_tool_T2_monitor.sh \
	test/debugger/test_tool_T7_learn_noaudit.sh \
	test/debugger/test_tool_T1_gdb_break.sh \
	test/debugger/test_tool_T8_break_ptc.sh \
	test/debugger/test_tool_T9_leak_stack.sh \
	test/debugger/test_tool_T10_walk_log.sh \
	test/debugger/test_tool_T12_rearm.sh \
	test/debugger/test_tool_T13_gdb_error_code.sh \
	test/debugger/test_tool_T14_lldb_status.sh \
	test/debugger/test_tool_T3_whatis_oversize.sh \
	test/debugger/test_tool_T6_whatis_colour.sh

# Generated API documentation goes to doxygen-out/, NOT docs/.
# docs/ is durable, version-controlled project documentation (plans, results,
# runbooks).  This target used to write into docs/ and clean-local used to
# `rm -rf docs`, so `make clean` silently deleted committed documentation.
html-local:
	mkdir -p doxygen-out
	doxygen Doxyfile

clean-local:
	rm -rf doxygen-out
	rm -f test/install/external_consumer

# install-check: prove an INSTALLED prefix is usable by an outside program.
#
# Installs into a throwaway DESTDIR and compiles + runs
# test/install/external_consumer.c against nothing but that prefix's
# include/ and lib/.  This fails if any installed header needs an
# uninstalled one ("config.h", umem_impl.h, ...), which is exactly what
# installing umem_rseq.h / umem_numa.h used to do, and also fails if the
# installed umem(1) cannot run.
#
# Run AFTER a successful build:  make install-check
install-check:
	@set -e; \
	d=$$(mktemp -d); \
	echo "install-check: DESTDIR=$$d"; \
	$(MAKE) $(AM_MAKEFLAGS) install DESTDIR=$$d >$$d/install.log 2>&1 || \
	    { echo "install-check: make install FAILED"; tail -30 $$d/install.log; exit 1; }; \
	inc=$$d$(includedir); lib=$$d$(libdir); bin=$$d$(bindir); \
	echo "install-check: compiling external consumer against $$inc"; \
	$(CC) -I$$inc -o $$d/external_consumer \
	    $(srcdir)/test/install/external_consumer.c \
	    -L$$lib -lumem -lpthread -lm || \
	    { echo "install-check: external consumer FAILED to build"; exit 1; }; \
	LD_LIBRARY_PATH=$$lib $$d/external_consumer; \
	echo "install-check: running installed umem(1)"; \
	LD_LIBRARY_PATH=$$lib $$bin/umem --help >/dev/null 2>&1 || \
	    LD_LIBRARY_PATH=$$lib $$bin/umem --version >/dev/null 2>&1 || \
	    { echo "install-check: installed umem(1) is not runnable"; exit 1; }; \
	test -x $$bin/umemctl || \
	    { echo "install-check: umemctl not installed"; exit 1; }; \
	echo "install-check: PASS (prefix $$d)"
.PHONY: install-check

# Coverage targets
if ENABLE_COVERAGE
coverage: check
	@echo "Generating coverage report..."
	lcov --capture --directory . --output-file coverage.info
	lcov --remove coverage.info '/usr/*' '*/test/*' --output-file coverage.info.cleaned
	genhtml coverage.info.cleaned --output-directory test/coverage
	@echo "Coverage report generated in test/coverage/index.html"

coverage-clean:
	@echo "Cleaning coverage data..."
	find . -name "*.gcda" -delete
	find . -name "*.gcno" -delete
	find . -name "*.gcov" -delete
	rm -f coverage.info coverage.info.cleaned
	rm -rf test/coverage
	@echo "Coverage data cleaned"
endif

# PGO targets
# Usage:
#   1. make pgo-generate  - Build instrumented version and collect profile
#   2. make pgo-use       - Build optimized version using profile data
#   3. make pgo-clean     - Remove profile data
pgo-generate:
	@echo "PGO Step 1: Building instrumented version..."
	$(MAKE) clean
	./configure --enable-pgo=generate
	$(MAKE) all
	@echo "PGO Step 2: Running benchmarks to collect profile data..."
	$(MAKE) check
	./test/bench/bench_main || true
	@echo "Profile data generated. Run 'make pgo-use' to build optimized version."

pgo-use:
	@echo "PGO Step 3: Building optimized version with profile data..."
	./configure --enable-pgo=use
	$(MAKE) all
	@echo "PGO build complete. This version is optimized for your workload."

pgo-clean:
	@echo "Cleaning PGO profile data..."
	find . -name "*.gcda" -delete
	rm -rf pgo-data
	@echo "PGO data cleaned"

# Generate compile_commands.json for clangd/LSP support
compile_commands.json:
	@echo "Generating compile_commands.json..."
	@$(PYTHON) $(srcdir)/gen_compile_commands.py $(srcdir)
	@echo "Generated compile_commands.json"

.PHONY: rpm coverage coverage-clean pgo-generate pgo-use pgo-clean compile_commands.json
rpm: dist-bzip2
	rpmbuild -ta $(distdir).tar.bz2
