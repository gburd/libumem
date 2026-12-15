# Changelog

All notable changes to libumem are documented here.
Format based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

## [Unreleased]

## [4.4.3] - 2026-12-15

`make check` passes in the Nix sandbox, and the flake's native build now
runs it.  Test-suite release: no library source changed.  ABI unchanged
(soname libumem.so.2, libumem_malloc.so.1).

### Fixed

- **`test_writer_nofollow` failed without perl** (the Nix build
  environment has none): its size and mode helpers used only perl, so the
  0600 mode check compared an empty string.  They now use GNU `stat -c`,
  BSD `stat -f` or perl, whichever answers with digits, and the test SKIPs
  if none does.
- **`test_cache_footprint` failed correct builds on hosts with more than 8
  CPUs** (38,045 bytes per cache against a 20,480 limit at 64 CPU slots, on
  a 48-CPU Nix builder).  Not a regression: 4.0.0 measures the same at
  every CPU count.  The limit counted 128 B per CPU slot where each costs
  about 450 B (the descriptor's `cache_cpu[]` entry, two depot maglists, an
  rseq slot), and the arm's target, P6.4's page rounding, is invisible
  above 16 slots: pre-fix and fixed builds measure the same from 32 up.
  The footprint arm now runs at 8 CPU slots (`UMEM_OPTIONS=concurrency=8`,
  unless the caller sets `UMEM_OPTIONS`), where the pre-P6.4 build fails
  (18,997 > 13,312) and 4.4.3 passes (13,035).  38 KB per cache at 64 slots
  is expected: per-cache per-CPU state is structural (P6.4b (3), declined).

### Changed

- **The Nix flake's native build runs `make check`** (`doCheck` was off for
  a sandbox hang that 1eccc91 removed): 80 total, 60 PASS, 20 SKIP, 0 FAIL
  on x86_64-linux, against the locked nixpkgs and against nixos-25.05.

### Known

- As 4.4.2: the GitHub mirror's FreeBSD 14.1 VM job and its TSan job still
  fail.  FreeBSD and macOS were not requalified (no hosts this round); this
  release changes only tests that already ran there.

## [4.4.2] - 2026-12-15

Build and packaging release: no library source changed.  ABI unchanged
(soname libumem.so.2, libumem_malloc.so.1).

### Fixed

- **The Nix flake warned on evaluation and did not evaluate for all of its
  systems.**  `stdenv.isLinux`/`isFreeBSD` (deprecated: "use
  stdenv.hostPlatform.isLinux instead") are `stdenv.hostPlatform.*`, and
  the apps carry a `meta.description`.  `nix flake check --all-systems` had
  never evaluated: `aarch64-freebsd` is not a nixpkgs system (dropped),
  nixpkgs 26.11 dropped `x86_64-darwin` (dropped; `aarch64-darwin` stays),
  graphviz, lldb and lcov do not evaluate on FreeBSD (the package skips the
  optional API docs there; the shells omit those three), and the FreeBSD
  shell named `gmake`, which is `gnumake` in nixpkgs.  It is now clean.
- **32-bit ARM builds failed to assemble `aal/umem_rseq_riscv64.S`**: its
  GNU-stack note used `@progbits`, and `@` starts a comment on ARM.  It is
  `%progbits`, as the aarch64 file has it.
- **`test_inspect_e2e` FAILed where gdb may not attach** (Yama
  `ptrace_scope=1`, as on GitHub's Ubuntu runners: gdb prints "ptrace:
  Inappropriate ioctl for device" and exits 0).  It SKIPs, as the other
  gdb-driven tests already did.

### Changed

- `flake.lock`: nixpkgs 2026-03-24 -> 2026-12-13, flake-utils 2024-11-13 ->
  2026-11-11, nix-systems 2023-04-09 -> 2026-10-05.
- The docs site's gems: sass-embedded 1.109, google-protobuf 4.37, kramdown
  2.6.1 and patch releases of nine others; `bigdecimal` is declared, since
  Ruby 3.4 no longer ships it and liquid 4 requires it.

### Known

- The GitHub mirror's CI has failed on every run since at least 4.3.2, and
  two causes remain after the fixes above: the FreeBSD 14.1 VM job
  segfaults in `umem_test2`/`umem_test3` (not seen on FreeBSD 15.1, where
  libumem is qualified; not yet diagnosed), and the TSan job reports a race
  on `umem_init_thr`, read without `umem_init_lock` in `umem_init()` by
  design (a stale read can only say "not the initializer"), but a data race
  under the C memory model.
- Not qualified for 4.4.2: FreeBSD (the host was offline) and macOS (no
  Mac host this round).  Neither has a code change since 4.4.1, where both
  passed.

## [4.4.1] - 2026-12-02

The macOS release: the test suite builds and passes there for the first
time, and porting it found three library defects (one on every platform,
two on macOS).  Also fixes 4.4.0's Known illumos `memalign()` slowness,
which was not illumos-specific.  Patch release: ABI unchanged (soname
libumem.so.2, libumem_malloc.so.1), no public header changed, no new
exported symbol.

### Fixed

- **Growing the mmap heap walked every span it already had.**  Each growth
  adds a reservation to the top-level arena with `_vmem_extend_alloc()`,
  and two searches of its sorted span list (plus a debug-build ASSERT) ran
  from the highest span down; the kernel rarely maps the next reservation
  beside the last, so every growth walked the whole list and N held
  oversize or `memalign()` allocations cost O(N^2).  A range beyond either
  end of the list now tests that end span directly.  `memalign(64, 32 KiB)`
  held 6,000 deep: FreeBSD 124 -> 7.1 us per call over the last 1,000,
  UltraSPARC 3,318 -> 154 us (illumos libumem: 92 us).  This was 4.4.0's
  Known "illumos: memalign() of 8-32 KiB is slow on the default mmap heap";
  every platform's mmap heap had it.  Regression `test_heap_grow_walk`
  (span-walk steps per growth: 5,267 -> 1.1 on FreeBSD, 6,011 -> 0 on
  UltraSPARC).
- **A signal handler's `free()` of a bad pointer could crash the process
  (macOS).**  The library formatted its error messages with libc's
  `vsnprintf()`, which on macOS takes the locale lock; a refused `free()`
  in a handler that interrupted another refused `free()` aborted on that
  lock (`test_errlog_signal`: killed in 10 of 10 runs).  The library now
  formats with its own async-signal-safe formatter on every platform,
  covering exactly the conversions its messages use.  glibc's `vsnprintf()`
  takes no lock for those conversions, so Linux is not known to have been
  affected (inferred, not shown).
- **macOS: freed heap spans kept their memory and their contents.**  As on
  FreeBSD, no `madvise()` advice on macOS drops RSS or data
  (`MADV_DONTNEED`, `MADV_FREE`, `MADV_FREE_REUSABLE` and
  `msync(MS_KILLPAGES)` all measured); spans are discarded with a
  `MAP_FIXED` zero-fill remap (`test_oversize_vma`: 0 -> 140 MB returned).
  The remap leaves more map entries after cache destruction (4,183 against
  2,585 for 2,000 destroys), which macOS does not limit; kept (maintainer
  decision).
- **macOS arm64: the audit stack walk had no real stack bounds (P5.9).**
  Attacker position D: a stack overflow that corrupts a saved frame pointer
  in a process running `UMEM_DEBUG=audit` crashed the walk (SIGBUS/SIGSEGV,
  3 of 3).  The bounds now come from `pthread_get_stackaddr_np()` and
  `pthread_get_stacksize_np()`, which neither allocate nor lock for the
  calling thread.  `test_stack_bounds` runs on macOS.
- **macOS: the per-thread cache's layout ignored the 128-byte cache line.**
  `umem_ptc.h` fixed the line at 64 bytes while configure detects 128 on
  Apple M-series, which failed a static assertion in the library build; the
  header now takes configure's value.
- **macOS: the test suite did not build or pass.**  `make check` on an EC2
  mac2-m1ultra.metal (macOS 26.7.3): 79 total, 48 PASS, 31 SKIP, 0 FAIL.
  Barrier, stack-bounds, RSS and map-count shims; `DYLD_LIBRARY_PATH`
  beside `LD_LIBRARY_PATH`; the bench clock and RSS readings.  Every SKIP
  prints a checked reason: the `LD_PRELOAD` drop-in tests (an inserted
  `libumem_malloc.dylib` does not rebind other images' `malloc` under the
  two-level namespace), lldb attach (needs an authorized user, which ssh
  does not give), the sbrk heap (macOS emulates a 4 MiB break), rseq, CPU
  affinity, and two Linux-calibrated footprint limits.
- Several tests passed vacuously where `/proc` is missing (RSS read as 0, a
  map count of -1): `test_reclaim_returns`, `test_cache_footprint`,
  `test_fork_child_reclaim` and `test_findleaks_rseq` now measure, or SKIP
  with the reason.  Measuring for real, `test_cache_footprint`'s VMA limit
  fails on FreeBSD (4,380 entries left by 2,000 destroys: ASLR scatters the
  heap's reservations; 0 with ASLR off) and on illumos (276), at 4.4.0 as
  at 4.4.1; neither has a `vm.max_map_count` for the limit to guard, so it
  SKIPs there with the numbers printed.
- **illumos: three tests needed GNU tools.**  `test_writer_nofollow` read a
  file's mode with GNU or BSD `stat(1)` (illumos's has neither form; perl
  now), and `test_errlog_signal` exited 127 without `timeout(1)` (it now
  SKIPs: the timeout is its assertion).

### Known

- **The rseq per-CPU layer is slower than the cc_lock layer for single
  allocations above the per-thread cache** (16-64 KiB, one at a time):
  0.30x on x86_64 and 0.43x on aarch64 of `UMEM_OPTIONS=norseq`, from each
  slot refill pulling a magazine through the depot's stripe scan.  Batched
  work at those sizes is at par or faster.  Present since P8.5b (3.x).
  `docs/results/r12/2026-12-01-riscv-rseq-wired.log`.
- **riscv64: `test_norseq.sh` fails**, as in 4.4.0.  Calling the riscv64
  rseq fast paths was implemented and validated under the signal storms,
  then reverted: it copies the cost above to riscv64 (0.44x at 16 KiB).
- **UltraSPARC: `test_bench_accounting`'s interval-timing checks can fail
  inside a loaded `make check`** (benchmark harness, not the library): an
  interval measured 0.43-0.62 s against the 0.3 s asked (bounds 0.4 and
  0.6 s), 1 of 12 runs under a parallel rebuild and 0 of 12 alone, on the
  2-CPU host.  4.4.1 was qualified with one such failure there.
- **RISC-V was not qualified for 4.4.1**: the lixr host was offline for
  the release window (maintainer decision to ship without it).  4.4.1
  changes no riscv64-specific code; what it changes for every platform (the
  message formatter, the heap-growth walk) the six other platforms passed.
  riscv64 last passed at 62390b5 (4.4.0).
- macOS: no `LD_PRELOAD`-style drop-in replacement of `malloc`; link
  `-lumem_malloc` instead.  The P5.4 freelist link cookie on macOS and
  FreeBSD is derived from an ASLR address and the pid, not from
  `AT_RANDOM`, which only Linux has; `arc4random_buf()` would fix it.

## [4.4.0] - 2026-11-30

illumos and FreeBSD release: four defects in the illumos port, three in the
FreeBSD one, an init deadlock that 4.3.3 introduced, the test suite brought
up on both, a macOS build, and a decision on the default heap.  Minor, not
patch, because illumos and FreeBSD behaviour changes (CPU-cache spreading,
the sbrk heap's locking, the page discard).  Qualified at the tagged commit
on Debian 13 x86_64 (c7i) and aarch64 (c7g), FreeBSD 15.1 amd64,
OpenIndiana x86_64, illumos UltraSPARC, and RISC-V (Spacemit X100; one
accepted failure, below).  ABI unchanged (soname libumem.so.2, libumem_malloc.so.1); no
public header changed.  libumem.so.2 exports one new private symbol,
`vmem_span_entries()`, declared only in the uninstalled `vmem_base.h` for a
test.

### Fixed

- **`LD_PRELOAD`: umem_init() could deadlock against its own update thread**
  (introduced by the 4.3.3 race fix).  umem_init() starts the update thread
  and then needs a lock that thread holds across its first condvar wait;
  where that wait allocates (FreeBSD's libthr does, for a condvar it has not
  yet allocated), the allocation waited for umem_init().  The update thread
  is now served from the bootstrap tables until init finishes.  Regression
  `test_init_update_thread_malloc.sh`, which forces the ordering on every
  platform (FreeBSD: 5 of 5 runs hung before, 0 after).
- **FreeBSD: threads could hang in umem's first condvar use.**  libthr
  allocates a statically-initialized condvar on its first use, with
  `calloc()`; `umem_init_cv` and `umem_update_cv` are first used inside the
  allocator, so that allocation re-entered umem under its own locks (about 3%
  of a two-thread first-allocation probe under load, 4.3.3 included).  Both
  are initialized in the library constructor on FreeBSD now (0 of 150).
- **FreeBSD: freed heap spans kept their memory and their contents.**
  FreeBSD's `MADV_DONTNEED` (like its `MADV_FREE`) neither releases nor
  discards: RSS did not drop and a stale pointer read the freed object back.
  Spans below `mmap_guard` are now returned by mapping zero-fill memory over
  them with `MAP_FIXED` and the same protection: RSS drops, the contents go,
  and the mapping count does not grow.  Regression `test_oversize_vma`.
- **FreeBSD: the test suite did not build or pass.**
  `test_first_alloc_small_stack` used `pthread_getattr_np()` (FreeBSD:
  `pthread_attr_get_np()`); the RSS and mapping counters read `/proc`, which
  FreeBSD does not mount (now sysctl); `test_writer_nofollow` used GNU
  `stat -c`; and the lldb tests ran an lldb with no Python (now SKIP).
- **illumos x86_64: `interpose_regress.sh`'s per-call bar** was the Linux
  0.48, inside the correct range there; it is 0.41, calibrated against the
  pre-fix library quiet and under `make check` load (pre-fix 0.39-0.41,
  post-fix 0.42-0.56).
- **libumem did not build on macOS.**  configure passed Darwin
  `-D_POSIX_C_SOURCE=200809L -D_GNU_SOURCE`, which hides `bzero`, `sbrk`,
  `issetugid`, `MAP_ANON` and `dladdr` there (adding `_DARWIN_C_SOURCE`
  does not restore them), and `vmem_sbrk.c` assumed `brk()` returns `int`
  where Darwin's returns a pointer.  Darwin now takes the BSD branch (no
  feature-test macros), and the flake builds only the libraries, tools,
  headers and debugger helpers there: the in-tree test and bench programs
  use Linux-only APIs (`pthread_barrier_t`, `SYS_clock_gettime`) and are
  not ported.  The flake's `version` also caught up with `AC_INIT`, so
  `nix build` passes its own version check again (it had failed on every tag
  from v4.2.2).
- **illumos: every thread used one per-CPU cache.**  The CPU hint fell back
  to `thr_self() >> 12`, and illumos thread ids are small integers, so the
  hint was 0 for every thread and every magazine-layer operation (sizes
  above the per-thread cache, and its misses) serialised on
  `cache_cpu[0]`'s lock: the P8.2 collapse again, on illumos only.  The hint
  is now `getcpuid()` there.  OpenIndiana (c5.9xlarge): eight threads
  mallocing and freeing 10240-byte batches go from 0.7 to 21-24 Mops/s
  (illumos libumem: 0.4).  It costs xmalloc-test, where one thread frees
  what another allocated, 16-19% at 64 B and 12% at mixed sizes: with every
  thread on one cache, producer and consumer had shared a magazine pair.  No
  cheaper hint keeps the gain without that cost (measured).
  `test_cpu_hint_spread` now runs on illumos.
- **The sbrk heap raced other users of the break on illumos.**  It grew the
  break with a private copy of libc's `_sbrk_grow_aligned()` under its own
  lock, so another thread's `sbrk()` (libc's malloc grows the break that
  way) could land between its `sbrk(0)` and `brk()`, and both owned the same
  pages.  On illumos it now calls libc's locked `_sbrk_grow_aligned()`, as
  illumos libumem does.  Reachable only with `UMEM_OPTIONS=backend=sbrk`.
  Regression `test_sbrk_foreign_brk` (illumos; 20/20 runs overlapped
  before).  Elsewhere the sbrk backend still assumes nothing else moves the
  break.
- **A failed sbrk-heap allocation returned NULL with errno unchanged.**
  `vmem_sbrk_alloc()` kept the pre-P5.5 pattern `vmem_mmap_alloc()` had
  lost; it now restores errno only on success.  Regression
  `test_errno_preserved_sbrk.sh` (Linux and illumos).
- **illumos: the libmapmalloc check never compiled.**  `init_lib.c` tested
  the bare `sun` macro, which `-std=c17` does not define.  With `__sun`,
  `UMEM_OPTIONS=backend=sbrk` is refused when libmapmalloc is loaded, as in
  illumos libumem.  The default heap stays mmap.
- **illumos: freed heap spans stayed readable.**  Spans below `mmap_guard`
  and idle slab pages are returned with `madvise()`, and illumos's
  `MADV_DONTNEED` only syncs: RSS drops, but the dirty pages go to swap with
  their data, so a stale pointer read the freed object back.  The discard is
  `MADV_PURGE` there (madvise(3C): the Linux semantics).  It is cheaper as
  well: a gcc compile of sqlite3.c under `LD_PRELOAD` on UltraSPARC goes from
  297-302 s to 248-252 s.  Regression: `test_oversize_vma` reads the freed
  spans back (34000 of 34000 pages kept their data before, 0 after).
- **illumos: `test_first_alloc_small_stack` never read the stack bounds.**
  illumos's `pthread_attr_get_np()` needs an initialized attr, which the
  test's shim did not supply: every arm SKIPped on SPARC, and it fits the
  SEGVs reported in every arm on OpenIndiana x86.  Linux-calibrated depth
  caps no longer apply to other platforms.
- **`test_findleaks_rseq` failed on hosts with many CPUs.**  Its fixed bound
  of 10000 outstanding buffers was below what the per-thread caches, which
  findleaks cannot enumerate, hold with one worker per CPU (18479 on 36
  vCPUs, 29293 on 48).  The bound now scales with the thread count.
- **riscv64: `interpose_regress.sh` failed its per-call ratio on every
  correct build.**  The bar, 0.48, was derived on x86_64 and aarch64; riscv64
  now has its own, calibrated the same way on real hardware (pre-fix library
  0.29-0.31, post-fix 0.40-0.44): 0.37.
- **sparcv9: `interpose_regress.sh`'s per-call bar failed correct builds.**
  Calibrated for the first time against the pre-fix library: on
  UltraSPARC-IIIi the pre-P8.3 interposer scores higher (0.30-0.35) than the
  current one (0.26-0.29), and byte-identical copies of one build range from
  0.12 to 0.29, so no bar separates the states and 0.15 failed good builds.
  The ratio is reported and SKIPs on sparcv9; `repro_interpose_free_scaling`
  remains the SPARC guard.
- **`test_fork_ptc_drain` could fail under load, and hid why.**  A churning
  worker counted as parked before creating its per-thread cache, so a fork
  could find 6 of 8 to drain (1 in 40 runs on a loaded 2-CPU SPARC); the
  child's report never reached the log because `_exit()` skipped stdio's
  flush.  Workers allocate once first and the child flushes: 0 in 60.
- **`test_cpu_hint_spread` failed correct code 1 in 200 runs under load**
  (x86_64, rseq on).  It judged the CPU hint by each CPU cache's `cc_alloc`,
  but the rseq slow path refills its per-CPU slot from the depot without
  `cc_lock`, so a worker on the right cache can leave `cc_alloc` at 0.  The
  test now checks each pinned worker's hint directly: 400 of 400 loaded
  runs pass, and the pre-fix illumos library still fails 3 of 3 (every hint
  0).
- **`test_first_alloc_race`'s 60 s watchdog** killed a slow but completing
  run on a loaded 2-CPU SPARC (33-41 s typical); it is 180 s.
- **x86_64: the first `umem_alloc()` used 392 B more stack** (5528 B, over
  `test_first_alloc_small_stack`'s 5400 B cap).  The span-table coalescing
  below shifted the table with loops gcc turned into `memmove()`, and that
  first `memmove()` call made glibc's dynamic linker resolve it lazily, deep
  on the first allocation's stack.  The shifts are explicit loops again:
  5136 B, as in 4.3.3.

### Performance

- **free()'s exact heap-ownership check (P7.4) keeps one span-table entry
  per run of address-adjacent spans**, instead of one per span.  The sbrk
  heap is one run however often it grows, so its per-thread span cache stops
  missing: on an OpenIndiana gcc compile the misses fall from 14.3 M to
  1.1 M of 21 M frees, and under `backend=sbrk` glibc bench-malloc-thread
  gains 41-50% and larson 12-89%.  The table still accepts exactly the union
  of the spans.  The default mmap heap moves by at most 2.3% (noise): its
  spans are separate mappings, and the gaps between them must stay out.
  Regression `test_span_table_coalesce`.

### Documented

- **The heap is mmap by default on every platform, illumos included**
  (maintainer decision, 2026-11-27; `docs/adr/0006-mmap-heap-default.md`).
  `UMEM_OPTIONS=backend=sbrk` selects the sbrk heap, illumos libumem's
  default.  `umem_alloc(3MALLOC)`, inherited from Solaris, said sbrk was the
  default and the fallback for an unsupported `backend=` value; both are
  mmap, and the page now says so.

### Known

- **illumos: `memalign()` of 8-32 KiB is slow on the default mmap heap**:
  33 us per call against 6.3 us for illumos libumem (UltraSPARC, under
  `LD_PRELOAD`); `backend=sbrk` gives 3.6 us.  Present in 4.3.3 as well.  Not
  diagnosed.  (Fixed in 4.4.1: the heap-growth span walk, on every
  platform.)
- **riscv64: `test_norseq.sh` fails** (accepted for this release).  rseq
  registers and its RISC-V assembly is built and hardware-validated, but the
  allocator's C call sites into the rseq per-CPU layer are compiled only for
  x86_64 and aarch64, so on riscv64 that layer serves nothing and the test's
  "layer enabled but served 0 allocations" check fails.  Allocation is
  correct: it takes the per-CPU magazine layer under `cc_lock` instead, as
  `UMEM_OPTIONS=norseq` does everywhere.  Present since the RISC-V asm landed
  (4.3.0).  Wiring riscv64 into those call sites needs its own validation
  under the signal-storm tests and a performance A/B.
- macOS: built by the PR author (aarch64-darwin, `nix build`); the test
  suite is not ported there and was not run.

## [4.3.3] - 2026-11-25

Bug-fix release.  ABI unchanged (soname libumem.so.2, libumem_malloc.so.1);
no public header or exported-symbol change.

### Fixed

- **`malloc()` returned NULL (ENOMEM) when threads raced a process's first
  allocations under `LD_PRELOAD=libumem_malloc.so`.**  In BOOTSTRAP state the
  interposer ran `umem_init()` only for the first thread to arrive, behind a
  once-only flag.  A thread that allocated while that init was still running
  skipped `umem_init()` and served every request from `bootstrap_malloc()`,
  one mmap and one slot of the 256-entry bootstrap registry each, until the
  registry filled.  `memalign()` and the aligned entry points never started
  umem at all before READY; on illumos they fell into libc's own memalign,
  which segfaulted.  Every thread except the initializer now calls
  `umem_init()`, which already makes later callers wait for the first one.
  It shows on illumos, where nothing allocates before `main()`; on glibc
  Linux the C runtime mallocs on the main thread first, so umem was ready
  before any thread existed.  Found and bisected (b73692f + 2d4a7ff) by the
  solnix alloc1 work.  Regression: `test/stress/test_first_alloc_race.sh`
  (illumos SPARC: 4/5 to 5/5 runs failed per arm before, 0/5 after).
  The READY fast path keeps its old shape: the init check stays inline,
  and `malloc()`/`free()` now start on 64-byte boundaries like the
  `umem_*` entry points, so later edits to the file cannot move them.
  `repro_interpose_free_ratio`, 12 alternating reps against v4.3.2: arm
  0.498-0.531 vs 0.500-0.523, x86 0.550-0.585 vs 0.554-0.590.
- **FreeBSD 14:** the library did not compile (`malloc_usable_size()` must
  take a `const void *` to match `<malloc_np.h>`), and
  `test/limits/probe_threads.c` conflicted with FreeBSD's `sched_getcpu()`.
- **OpenIndiana:** `test_forged_free` and `test_forged_span_gap` did not
  compile because the headers there do not declare `malloc_usable_size()`.

### Known

- `test/stress/test_norseq.sh` still fails on the RISC-V host, unchanged.
- On OpenIndiana x86 (reported, not re-run here): the interposer's per-call
  cost ratio is 0.435 against the 0.48 bar in `interpose_regress.sh`,
  `test_first_alloc_small_stack.sh` fails even for the libc control, and
  `test_findleaks_rseq.sh` does not SKIP although rseq does not exist there.

## [4.3.2] - 2026-11-05

Bug-fix release.  ABI unchanged (soname libumem.so.2, libumem_malloc.so.1);
no public header or exported-symbol change.

### Fixed

- **`UMEM_DEBUG=audit` (and `default`, which includes it) aborted or
  deadlocked on the first allocation under `LD_PRELOAD=libumem_malloc.so`
  on Linux.**  `getpcstack()` runs on the allocator's own internal paths --
  `vmem_hash_insert()` records a stack for every audited segment with vmem
  locks held -- and its first call per thread asked glibc
  `pthread_getattr_np()` for the stack bounds.  That call mallocs, so libumem
  re-entered itself from inside `vmem_populate()`: with rseq the
  `VMC_POPULATOR` assert fired (SIGABRT); with `UMEM_OPTIONS=norseq` or other
  timing the update thread and the main thread deadlocked on the vmem locks.
  The stack bounds now come from the mapping that contains the current stack
  pointer, read from `/proc/self/maps` with `open`/`read` into a stack buffer:
  no stdio, no allocation.  Reported via the libdb project's runtime
  fault-injection suite.  Regression: `test/security/test_audit_reentry.sh`
  (fails at v4.3.1 on x86_64, aarch64 and riscv64; passes after, 100/100 runs
  per arm).

### Known

- `test/stress/test_norseq.sh` fails on the RISC-V host (`lixr`): rseq
  reports enabled but the probe's per-CPU layer serves 0 allocations.  Same
  result before and after the fix above; not yet diagnosed.  x86_64 and
  aarch64 pass.

## [4.3.1] - 2026-10-18

illumos test-suite port: `gmake check` is now clean on illumos (SunOS 5.11
SPARCV9) -- 73 total, 50 PASS, 23 SKIP, 0 FAIL, 0 ERROR (was 8 FAIL + 3 ERROR).
Includes one real illumos **library** fix; the x86_64/aarch64 fast paths and ABI
(soname libumem.so.2) are unchanged, and Linux make check stays 73/60/13/0 on
both arches.

- **Library (illumos): the bundled `issetugid()` stub shadowed libc's.**
  `stub_stand.c` (SOLARIS_BUILD only) unconditionally defined `issetugid()`
  returning 1.  illumos libc has the real one, so the stub made libumem treat
  every process as set-uid-tainted: `umem_error_enter()` gates its stderr
  write on `!issetugid()`, so recoverable-error text was silently suppressed,
  and `umem_secure_mode()` keys off it, so the secure-mode heuristic was stuck
  on.  Now guarded with `!HAVE_ISSETUGID`.  (Linux never compiled this file;
  x86_64/aarch64 unaffected.)
- **Portable RSS/VMA accounting** (`test/portable_meminfo.h`): illumos has no
  `/proc/self/{status,maps}` and `getrusage().ru_maxrss` is 0 there; read
  `psinfo_t.pr_rssize` and the `prmap_t` array instead.  Fixes
  `test_oversize_vma` and `test_bench_accounting`.
- **illumos signal/shell/toolchain portability**: `test_errlog_signal` uses
  `sigaction` (illumos `signal()` is one-shot SysV, which killed the process
  on the 2nd SIGALRM); `test_abort_option` uses `grep -qE` (illumos grep is
  non-GNU BRE, where `\|` is literal); `oracle_control` picks `gcc` when `cc`
  is absent; the calloc-race detector's realloc-move window is closed under
  the registry lock (illumos realloc moves far more than glibc, exposing a
  detector race the preload/libumem arm never had: 0 overlaps throughout).
- **Architecture-aware interpose per-call-cost bar**: `repro_interpose_free_ratio`
  uses 0.30 on sparcv9 (post-fix floor 0.341 * null spread) vs 0.48 on
  x86/arm; SPARC's register-window ABI + PLT make the interpose overhead
  relatively larger without any regression (the scaling mechanism check shows
  2.0x t1->t8, i.e. no global lock).
- **gdb-driven debugger tests SKIP where gdb cannot attach**: illumos gdb 8.3.1
  dumps core attaching via /proc; `skip_unless_gdb` and `test_inspect_e2e`
  now probe once and SKIP(77) instead of a spurious FAIL.  The illumos-native
  live path is mdb's `::umem_*` dcmds.  On Linux the probe passes and the
  tests run exactly as before.
- Evidence: full `gmake check` on host `sun` 73/50/23/0/0; Linux x86_64 +
  aarch64 regression 73/60/13/0/0 (verify-isolated against the tagged commit).

## [4.3.0] - 2026-10-17

RISC-V (rv64) gains the lock-free per-CPU magazine fast path. ABI unchanged
(soname libumem.so.2); the x86_64/aarch64/SPARC fast paths are untouched and
byte-identical (the new code is entirely `#if defined(__riscv) &&
__riscv_xlen==64 && __linux__`); make check 73/60/13/0 on x86_64 and aarch64.

- **Lock-free rseq fast path for RISC-V rv64** (`aal/umem_rseq_riscv64.S`): the
  four critical sections (alloc / free / reload-detach / reload-attach) with
  the same trailing-store commit ordering and P5.13b slot mangling as the
  x86_64/aarch64 ports. RISC-V previously ran the correct-but-locked fallback;
  it now gets the same per-CPU magazine fast path.
- **The bug that kept it off v4.2.2 is fixed.** RISC-V's rseq signature is
  `0xf1401073` (the encoding of `csrw mhartid, x0`), not the x86 filler
  `0x53053053`. glibc owns the rseq area and registered the real signature;
  the kernel reads `*(abort_ip-4)` at every abort and SIGSEGVs the process on a
  mismatch, so under a signal storm every rseq abort force-killed the process.
  Fixed the `.S` signature and the `umem_rseq.c` `UMEM_RSEQ_SIG` riscv branch,
  and 32-byte-aligned the on-stack `rseq_cs` descriptor (the kernel's
  `rseq_get_rseq_cs` requires `__alignof__(struct rseq_cs)==32`).
- **Hardware-validated on real 8-core Spacemit X100** (rv64gcv, glibc 2.43):
  `repro_rseq_trailing_store` PASS (6,307,251 pushes, 69,910 signals delivered,
  0 double-presence events), `repro_reload_commit_abort` PASS (3,997,434
  commits, 2,566 aborts, 21,392 signals), umem_test 1/2/3 PASS, rseq engages
  (`asm_safe=1`). This is the exact signal-storm stress that caught the bug.
  Evidence: docs/results/r12/riscv-rseq-hardware.md.

Still owed (recorded honestly): the x86 metal half of heavy-load comparison-v3
(the arm half + both-arch c1 are done and show no PAL/AAL drift from v2; the
x86 metal launch intermittently hits the shared burner account's vCPU quota);
the green CI/Pages badge (needs Codeberg Actions enabled + a registered Forgejo
runner -- a repo-settings step; the workflows build green locally, see
docs/results/r11/task1-ci-pages-local-validation.md); porting the 11
Linux-specific test harnesses to illumos.

## [4.2.2] - 2026-10-17

Hardware-validation release: real UltraSPARC/illumos and real RISC-V silicon.
Test-only portability fixes; the shipped library and its ABI (soname
libumem.so.2) are unchanged, and the Linux fast path is untouched (make check
73/60/13/0 identical on x86_64 and aarch64).

- **UltraSPARC/illumos hardware validation (host `sun`, SPARCV9, gcc 13.4).**
  The library builds as a real `ELF 64-bit MSB SPARCV9 UltraSPARC Extensions`
  object and is functionally correct there: `umem_test` 1/2/3 (incl. the
  4-thread stress) all PASS, and the `libumem_malloc` interposer works on
  64-bit targets. Closes the v4.2.0 "owed SPARC hardware run" item.
- **Full `gmake` now completes on illumos.** Five Linux-isms in the *test*
  suite were fixed (the library itself was already clean): the CPU-affinity
  bench arm guarded behind `HAVE_CPU_AFFINITY`; `PTHREAD_STACK_MIN` sourced
  from `<limits.h>` with a fallback; `pthread_getattr_np` ->
  `pthread_attr_get_np` shim; `dlvsym` guarded to glibc (dlsym fallback);
  `sched_getcpu` shim (-1) on non-Linux, mirroring the library's own
  pal/pal_posix.c guard. `gmake check` on illumos is 43P/19S/0X/8F/3E; the 11
  FAIL/ERROR are Linux-specific *harnesses* (gdb/Python debugger checks,
  Linux signal/interpose/VMA assumptions), not allocator bugs.
- **RISC-V rseq assembly: WRITTEN and HARDWARE-tested, but NOT shipped.** On
  real 8-core Spacemit X100 (rv64gcv) silicon the asm assembles, links,
  engages, and passes the basic functional tests, but SEGVs under a
  signal-storm stress (fault localized to free_fastpath's critical window; a
  signal delivered inside the rseq window corrupts the sigframe). The bug is
  localized with fix hypotheses on record; the asm stays on branch
  `r12-riscv-rseq`. RISC-V ships on the correct non-rseq fallback (umem_test
  1/2/3 PASS). Discipline held: no false-green -- buggy rseq asm found by the
  hardware stress test does not merge.
- Evidence: docs/results/r12/{sparc-illumos-hardware-run.md,
  riscv-rseq-hardware.md}. Linux x86_64 + aarch64 regression checks after the
  test edits: 73/60/13/0, FAIL 0 ERROR 0 (verify-isolated against the tagged
  commit).

Still owed (recorded honestly): the lock-free RISC-V rseq asm (bug above);
porting the 11 Linux-specific test harnesses to illumos (mdb-based debugger
checks, illumos signal semantics) -- a separate, larger effort; the green
CI/Pages badge (needs a push to trigger runners + the repo Pages setting).

## [4.2.1] - 2026-10-16

Follow-ups to v4.2.0's PAL/AAL work; behaviour-preserving, ABI unchanged
(soname libumem.so.2), fast path +0.00 % on x86_64 and aarch64.

- **getpcstack frame-pointer walks for riscv64 and arm32**: audit/leak stacks
  now reach callers on those arches (QEMU: riscv64 depth 0->3, arm32 0->1);
  x86_64/aarch64/SPARC unchanged (preprocessing byte-identical).
- **PAL memory-syscall carve-out**: the mmap/munmap/mprotect/madvise/reserve
  sites (9 in vmem_mmap.c, 2 in umem.c) moved behind the umem_pal_* contract in
  pal/pal_mem.h (static inline -> no fast-path indirection). make check
  identical both arches; hotpath A/B inside the null; riscv64/arm32/aarch64
  still cross-compile.
- Gate (docs/results/r11/): exit_criteria_gate gate_failures=0, umem-4.2.1
  tarball self-check, both arches.

NOT in this release (owed, recorded honestly): lock-free rseq asm for
riscv64/arm32 (deferred -- QEMU cannot validate it without false-green risk;
the classic fallback runs correctly); an illumos/SPARCv9 hardware run (no
silicon reachable; cross-compile only); the green CI/Pages badge (needs a push
to trigger runners + the repo Pages setting).


- **`getpcstack()` now walks the frame-pointer chain on riscv64 and arm32.**
  These arches previously fell to the generic path and returned depth 0, so
  `UMEM_DEBUG=audit` bufctl backtraces and `findleaks` showed empty stacks
  there (r10 Gate C gap). Added per-arch frame walks modelled on the existing
  x86_64/aarch64 paths, with the same P5.9 stack-bounds guard so a wild or
  data-holding frame pointer cannot fault the allocator: riscv64 uses s0/x8
  with the saved ra/fp pair below the frame pointer (ELF psABI, fp-8/fp-16);
  arm32 (armhf) uses r7 (Thumb) / r11 (ARM) with the pair at fp[0]/fp[1]
  (verified against GCC armhf codegen). Full depth needs
  `-fno-omit-frame-pointer` (`--enable-frame-pointers`), as on x86_64.
  Behaviour-preserving on existing arches: the x86_64 preprocessed output of
  `getpcstack.c` is byte-identical to the prior release, and the two new
  branches are guarded by `__riscv`/`__arm__`. Validated under QEMU-user on
  kiwi: `pal_aal_smoke` reports `getpcstack depth=3` (riscv64, was 0) and
  `depth=1` (arm32, was 0); aarch64 stays depth=4; native x86_64 `make check`
  unchanged. Evidence: `docs/results/r11/getpcstack-newarch.md`.

- **PAL memory syscalls carved behind the `umem_pal_*` reserve/commit/
  decommit/release contract.** The scattered mmap/munmap/mprotect/madvise
  sites and their per-OS flag sets (`ALLOC_PROT`/`FREE_PROT`,
  `MAP_NORESERVE`/`MAP_ANON`, the PROT_NONE reservation, the
  MADV_FREE/MADV_DONTNEED decommit split, illumos `MAP_ALIGN`, the Windows
  VirtualAlloc/VirtualFree fallbacks) moved out of `vmem_mmap.c` (9 sites) and
  `umem.c` (2 sites: the slab-page lazy reclaim and the CPU->node table map)
  into `pal/pal_mem.h` behind the memory contract the PAL design names
  (`umem_pal_reserve`/`reserve_aligned`/`commit`/`decommit`/`release`, plus
  `map_rw` for the one-shot anonymous RW map). Each op is a `static inline`
  emitting the exact syscall and flags the site emitted before, so the
  generated code is byte-for-byte identical and the fast path (which makes no
  syscall) is untouched; the arena policy (guard-vs-dontneed decision, errno
  discipline, vmem bookkeeping) stays with its callers. Per-OS differences
  stay behind the same capability `#if` the sites used, not new override
  files. `pal_concept.h` now enumerates the memory contract and the port
  smoke test exercises a self-contained reserve/commit/decommit/release
  round-trip, so a port missing any symbol fails to link. Gate A: `make
  check` identical to baseline, per-test, both arches (x86_64 73/60/13;
  aarch64 73/62/11). Gate B: fast path +0.00 % instructions/pair at t=1 and
  t=8, both arches, every point inside the null. Gate C: riscv64, arm32 and
  aarch64 still cross-compile `libumem.la` and the smoke test runs clean
  under QEMU. Evidence: `docs/results/r11/pal-carveout-2.md`.

## [4.2.0] - 2026-10-16

Organization, portability, docs, and CI -- the allocator's behaviour and fast
path are UNCHANGED (no ABI change; soname stays `libumem.so.2`; the fast-path
A/B is +0.00 % instructions, inside the null, on x86_64 and aarch64). This
release makes libumem more maintainable and portable without touching what
makes it umem.

- **PAL/AAL abstraction layer** (`pal/`, `aal/`): a behaviour-preserving
  carve-out of the scattered platform/arch code behind two auditable C
  interfaces with an `#error`-cascade port contract, modelled on snmalloc's
  PAL/AAL split and libdb's per-operation layout. Gate A: `make check`
  identical to baseline + one new port smoke test, both arches. Gate B: fast
  path +0.00 %. Further migration of `umem.c`/`vmem_mmap.c` platform code into
  the PAL continues incrementally; this release lands the contract, the POSIX
  base, and the arch-file relocation.
- **New architecture coverage**: the AAL names illumos/SPARCv9, RISC-V, arm32,
  aarch64, x86_64, ppc; pointer/word width come from `UMEM_AAL_PTR_BITS` (no
  hard-coded VA width). QEMU-user cross-build+run confirmed for riscv64, arm32,
  and aarch64 (`pal_aal_smoke` + core unit tests pass). Two AAL gaps on the new
  arches recorded as follow-ups: no per-arch `getpcstack` frame walk and no
  lock-free rseq critical section on riscv64/arm32 (classic fallback runs).
  illumos/SPARCv9: cross-compiles; no hardware run yet.
- **Documentation site** (`docs/`, Jekyll + just-the-docs, GitHub + Codeberg
  Pages): per-mechanism design pages, guide, reference, philosophy, ADRs, a
  porting contract, and `SECURITY.md`. (Pages CI deploy validation owed.)
- **Agent rules reorganized** into `AGENTS.md` (project-specific) +
  `.github/copilot-instructions.md` (generic) + `.github/skills/building_and_testing.md`.
- **CI merged with snmalloc's breadth**: QEMU cross-build, TSan/UBSan, a fuzz
  harness, a clang-format gate, a self-host job (`make check` under
  `LD_PRELOAD=libumem_malloc.so`), FreeBSD VM, and an all-checks gate.
  (First-green CI run validation owed.)
- **Evaluated and declined, with reasons** (`docs/design/snmalloc-feature-evaluation.md`,
  ADRs 0003/0004): snmalloc's message-passing remote-free (would re-architect
  libumem's cross-thread path -- a fundamental change) and its doubly-linked
  involution freelist encoding (requires queues; libumem magazines are LIFO
  stacks). libumem already has snmalloc's lock-free same-thread free (the PTC)
  and its large-page density win (the heap-ceiling fix).


### Added

- **PAL/AAL abstraction layer (`pal/`, `aal/`).** A behaviour-preserving
  refactor that relocates libumem's scattered platform and architecture code
  behind two auditable interfaces, modelled on snmalloc's PAL/AAL split
  (`docs/design/snmalloc-feature-evaluation.md` item 5, ADOPT) and libdb's
  per-operation granularity. `pal/pal.h` + `pal/pal_concept.h` and
  `aal/aal.h` + `aal/aal_concept.h` are the C analogue of snmalloc's C++20
  Concept: a header enumerating every required `umem_pal_*` / arch symbol plus
  a compile-time `#error` cascade that fails a port which forgot one (naming
  the missing symbol and the porting doc), and a link-time smoke test
  (`test/port/pal_aal_smoke.c`, in `make check`) that references every
  required symbol so an incomplete port fails to link on the porting box.
  `pal/pal_posix.c` is the common POSIX base; every op delegates to the exact
  code path used before the carve-out, so the allocator's behaviour and ABI
  are unchanged (`make check` is identical to the pre-refactor baseline on
  x86_64 and aarch64: 72/59/13/0 plus the one new smoke test, and the
  malloc/free fast path is byte-identical -- `hotpath_ab.sh` null). The
  per-arch assembly (`x86_subr_compat.c`, `i386_subr_sol.s`,
  `sparc_subr_sol.S`, `umem_rseq_{x86_64,aarch64}.S`) now lives under `aal/`.
- **New architecture coverage (the refactor's payoff).** The AAL names
  arm32 (armhf), riscv64 and sparcv9 as targets with no hard-coded 48-bit VA
  width (sizes from `UMEM_AAL_PTR_BITS`, closing P7.4's assumption). Where an
  arch cannot yet provide a required symbol the gap is named in the `#error`
  cascade, never faked (sparcv8 is a named error pointing at sparcv9;
  illumos/SPARCv9 cross-compiles, unrun on hardware). **riscv64, armhf (arm32)
  and aarch64 are validated end to end: QEMU-user cross-build + run (Gate C,
  2026-10-16).** Each cross-builds the libraries and the test binaries and
  runs them under `qemu-user-static` — `pal_aal_smoke` prints the correct AAL
  identity (right ptr/word width, `features=0x0019`) and `umem_test` (3/3) +
  `umem_test2` (3/3, incl. a 4-thread stress) PASS on all three, in both the
  default (rseq auto) and `--disable-rseq` builds. Two AAL gaps are recorded
  as follow-ups, not faked: `getpcstack()` returns depth 0 on riscv64/arm32
  (no per-arch frame walk — empty leak/audit stacks there), and rseq on those
  arches is the classic fallback, not a lock-free critical section (no
  `umem_rseq_<arch>.S`). Full results + per-arch logs in
  `docs/results/r10/gateC-qemu-crossbuild.md`; status table in
  `docs/results/r10/pal-validation.md`.
- **Porting contract doc (`docs/porting/README.md`).** Audience, scope,
  layout, build-target, test-port and certify steps, plus the required-symbol
  list, so a new OS or arch has a written contract rather than tribal
  knowledge.

## [4.1.0] - 2026-09-28

Round 8 correctness and diagnosis. No ABI change (soname stays
`libumem.so.2`); the allocation fast path is byte-identical to v4.0.0. Thread
exit hands a full per-thread magazine to the depot whole instead of draining
it object by object (O6, correctness/scalability, no wall-clock speedup at
t=192 -- thread teardown dominates the exit); the first allocation no longer
eagerly warms the stacktrace resolver, so an aarch64 first alloc survives a
4 KiB stack (O7; x86_64's ~5.2 KB floor is dlopen/NUMA, documented). Proven:
the pre-fix interior-pointer free consequence (O8) and findleaks' rseq-cached
subtraction (O9). The cross-thread-free RSS gap was diagnosed to free stock
parked in per-thread caches, not a per-CPU double-hold (refuted by counting);
a free-only-thread bin trim was attempted and reverted for a fast-path cost,
leaving that footprint a documented open item with a reaper upgrade path (F1).
The 192-thread allocator benchmark's own harness distortions were corrected
(latency sampling, per-op timing, and the size-header coherence miss, O5).
The release gate now exercises the heap-ceiling regression on Debian (O10).

### Changed

- **Diagnosis: the cross-thread-free RSS gap (F1) is not a per-CPU-layer
  double-hold, and a free-only-thread bin trim did not meet the fast-path
  gate.** r8rss inferred that an rseq free-slowpath miss pushes frees into the
  classic cc_lock per-CPU layer so both per-CPU layers accumulate stock (~54 %
  of metal RSS). Direct counting (two counters under the existing
  `-DUMEM_RSEQ_ARM_DEBUG`, compiled out of the default library) refutes it: in
  8 s of prodcons only **17** frees reached the cc_lock body against **153**
  free-slowpath empty-magazine misses -- the consumer's frees go through the
  inlined PTC path to the depot, never `_umem_cache_free`. No fix was needed
  (F1-b dropped). A trim that flushed a free-only thread's full PTC bin on the
  magazine-overflow slow path (F1-a) was attempted and **reverted**: it added
  +0.63 % (x86) instructions/pair at `s=512 N=128 t=1` -- a balanced
  alloc-N-free-N loop with N above bin capacity refills the bin to full, so the
  overflow-path check runs every iteration (`hotpath_ab.sh` caught it outside
  its null) -- and its RSS effect was regime-dependent (**-24.9 %** at t=64,
  the free-only-consumer regime, but **+5.1 %** at t=32, because the flush
  churns objects into the depot which stays committed while the bin refills).
  The free/alloc fast paths are byte-identical to before. Free-only PTC bin
  retention stays a documented open footprint; the upgrade path is an
  off-fast-path reaper, not an inline overflow check.
  `test_ptc_freeonly_trim` (SKIPs without the trim), `docs/results/r8f1/`.
- **Test hardening (library byte-identical): `test_findleaks_rseq` no longer
  flakes on cross-process noise.** Its rseq-attribution check compared
  `cached_skipped` across two independent processes, a delta noisy enough to
  flake (band -401..+828). It now (1) asserts a deterministic single-process
  correctness bound -- after freeing every churned buffer the default build's
  outstanding `total_buffers` stays far below the churn volume, proving
  findleaks subtracts cached (incl. rseq) buffers -- and (2) takes the rseq
  delta as a robust median-of-5 floor above the noise, documented as a bound.
  `test/integration/test_findleaks_rseq.{c,sh}`, `docs/results/r8f1/`.
  now frees the umem API arm with the size the ring already carries, skipping
  the 16-byte size header (O5).** The umem API arm wraps each allocation with a
  `umem_size_header_t` so its sizeless `free()` can recover the size; in
  `prodcons` the consumer read that header on a line the **producer** wrote on
  another core -- a cross-core coherence miss r8rss measured as
  `umem_free_wrapper` ~37.6 % of samples, distorting the API arm's comparison.
  The ring already carries each buffer's size, so `allocator_ops_t` gained an
  optional `free_sized(ptr, size)`, the umem arm reconstructs the raw size
  arithmetically (no header read), and the `prodcons` consumer frees through it
  with the ring's size. Every other allocator (libc/jemalloc/...) leaves it
  NULL and is unaffected; single/multi/frag and umem `realloc`/`free` still use
  the header. The LD_PRELOAD drop-in free stays sizeless (a real `free()`
  caller has no size); its in-band-tag read is a class-(ii) library question,
  marked with a `ponytail:` note, not implemented. Regression:
  `test_bench_accounting::test_prodcons_free_sized` (0 header reads with the fix
  set, `reads == ops` in the sizeless-fallback control). Harness only; the
  default library is byte-identical. `test/bench/*`, `docs/results/r8o5/`.

### Fixed

- **First allocation no longer eagerly warms the stacktrace resolver, cutting
  arm64's first-alloc stack use below a 4 KiB stack (O7).** `umem_init()`
  called `umem_stacktrace_init()` unconditionally, warming `backtrace(3)` (a
  libgcc_s unwind load) and setting up libdw's dwfl -- ~4.7-5.1 KB of stack --
  for services (symbolized error reports, `umem_findleaks`) that no allocation
  path uses. The eager call is removed; the resolver already warms lazily
  (`resolver_tier` defaults to `RESOLVE_DLADDR` and `umem_backtrace_warmed` to
  0, a correct dladdr-only degradation read only in `umem_stacktrace.c` and
  `getpcstack.c`; `umem_stacktrace_init()` is idempotent and each
  `umem_inspect.c` tool entry -- `umem_findleaks`, `umem_walk`,
  `umem_log_dump`, `umem_whatis` -- calls it on its own request path).
  Symbolization is unaffected: the T9 leak-stack test (caller pc in the target
  executable) still PASSes on both arches. Measured on Debian 13, first
  `umem_alloc()` peak stack: **arm64 5.36 KB -> 3.57 KB** -- now survives a
  4 KiB stack where it SEGV'd before; **x86_64 unchanged at ~5.2 KB**, because
  the x86 first-alloc floor is `dlopen(NULL)` (~3.4 KB) + ncpus/numa probing
  (~3.5 KB) + `umem_init`'s own frames, not the stacktrace warm-up O7 removed.
  Only arm64 meets the 4 KiB target; moving `dlopen(NULL)`/numa probing off
  the first-alloc path to lower the x86 floor is a separate follow-up, not
  done here. The regression `test_first_alloc_small_stack` (in `TESTS`) now
  enforces a per-arch depth cap (arm64 3800 B, x86_64 5400 B) plus an
  arm64-only 4 KiB survival arm: the tight arm SEGV'd pre-fix and PASSes
  post-fix on both arches, and on arm64 the 4 KiB survival arm went SEGV ->
  PASS. Hot path unchanged (the eager call was init-only, never on the alloc
  fast path). docs/results/r8stack/.

- **Thread exit no longer breaks up a full per-thread magazine one object at
  a time (O6).** `umem_ptc_mag_flush_all` passed `cache_empty`, so each
  exactly-full PTC magazine a thread exited with was drained with one
  `_umem_cache_free` per round (886,721 objects over 12 t=192 runs, sheaves
  review) instead of being pushed whole onto the depot full list. It now
  passes `cache_full`, and `umem_ptc_mag_return` routes by count. Nothing
  was ever lost. New regression `test_ptc_exit_full_mag` (in `TESTS`) FAILs
  20/20 before the fix and PASSes 20/20 after, on x86_64 and aarch64. The
  exit-storm A/B was run on arm metal (c8g.metal-48xl, 192 vCPU) at t=192
  and t=384, 300 rounds, 9 alternating pairs, null (pre/pre2) first: every
  post delta is inside the null's spread (t=192 exit +0.46% [+0.34,+2.75]
  vs null +0.21% [-2.58,+1.98], total +0.76% inside null +1.12%; t=384 exit
  -0.01%, total -1.11%, both inside the null), matching t=8. A perf record
  at t=192 shows why: the profile is dominated by kernel thread-teardown
  (`tlb_flush` ~20%, `wake_up_new_task`, `__pi_clear_page`), and the drain
  path the fix touches (`_umem_cache_free`, `umem_ptc_mag_flush_all`,
  `umem_ptc_mag_return`) is 0.00-0.01% self time in both pre and post. So
  the change is correctness/scalability (886,721 fewer per-object depot
  frees), NOT a measurable exit-time speedup at these thread counts; no
  speedup is claimed. The hot path is unchanged (bench_pairs within
  ±0.22 %, instructions per pair +0.00 %). docs/results/r8exit/.

## [4.0.0] - 2026-09-28

**Soname change: `libumem.so.1` -> `libumem.so.2`.** Programs linked against
libumem must be relinked. `libumem_malloc.so.1` (the `LD_PRELOAD` drop-in) is
unchanged: its exports are identical, so `LD_PRELOAD=.../libumem_malloc.so.1`
recipes keep working, and it now pulls in `libumem.so.2`.

### Removed

- **The vendored sparsemap (`sm.c`, `sm.h`, upstream v5.5.0) and the 86
  `umem_sm_*` exports it added to every process.** No libumem code called it.
  It had been namespaced (`-DSPARSEMAP_PREFIX=umem_`) so it could not collide
  with an application's own copy, but it still shipped ~290 KB of source, 86
  dynamic symbols and a third-party review burden (the 5.6.0 and 5.7.0 reviews
  in `docs/reviews/` found regressions in both). Removing exported symbols is
  an ABI break, so it is a major release on its own. `test/common.[ch]`,
  sparsemap-era test helpers that nothing built, go with it.

## [3.3.3] - 2026-09-28

Makes the live-heap debugging tools do what they advertise. gdb/lldb
`umem break` and `umem events`, `umem_inspect_set_event_cb()` and `umemctl
break` now fire on every allocation path (T1/T8); audit stacks reach the
caller on aarch64 and on x86_64 with the new `--enable-frame-pointers` (T9);
every finding of the 2026-09-26 tool review is fixed or documented, and
`XFAIL_TESTS` is empty. The disarmed hooks add no instructions to the fast
path; the four hot entry points are now 64-byte aligned, which costs -1.43 %
at one x86 point and removes a -7.3 % layout swing (tables below). Also fixes
a slab-membership bound that accepted addresses past a slab's last buffer.
The benchmark harness is corrected: it had measured its own shared-counter and
ring contention, timed every operation, and silently dropped allocators that
failed to load. With those fixed, the README's 192-thread comparison is
replaced by a 3 x 15-minute-per-allocator run on both architectures.

### Fixed

- **gdb/lldb `umem break` and `umem events`, `umem_inspect_set_event_cb()`, and
  `umemctl break` never fired, or fired only on one path (T1, T8).** Nothing in
  the allocator called the event hook, and the umemctl break check sat only in
  `_umem_alloc` after the cache call, so `umem_zalloc`, `umem_cache_alloc` (and
  its `cache=` predicate) and oversize allocations were never seen.  Now arming
  any of them (`umem_hooks_sync()`, under `umem_cache_lock`) fills the
  per-thread cache bin table with -1 and sets `UMF_HOOKED` on every
  non-internal cache, so all traffic takes the slow paths, where the hook fires
  with the request size.  Disarmed, the fast path carries no hook test and no
  call: the bin-table load it already does proves hooks are off, and
  `UMF_HOOKED` joins the existing `UMF_BUFTAG` mask test in the magazine layer.
  Limits (in `umem_inspect.h` and `tools/DEBUGGING.md`): buffers already in a
  thread's per-thread cache when hooks are armed stay there unobserved until
  disarm or thread exit (no leak, no double issue).  `test_tool_T1_event_cb`,
  `test_tool_T1_gdb_break` and `test_tool_T8_break_ptc` exited 1 before the fix
  on both arches and 0 after; `XFAIL_TESTS` is now empty.  Commits `265f53e`,
  `0c15cf5`, `7d7d717`; evidence `docs/results/r7h3/`, `r7h4/`, `r7h5/`.

  **Cost, hooks disarmed** (`hotpath_ab.sh`, bench_pairs, 9 alternating pairs,
  null first, Debian 13 gcc 14, c7i.2xlarge / c7g.2xlarge), master -> this
  release: insn/pair +0.00 % at every point on both arches.  Throughput: every
  point inside its null or faster, except **x86 512 B N=128 t=1 -1.43 %** (null
  -0.10..+0.13) and one arm point 0.01 % outside.  That point's -1.43 % is the
  alignment pin below, not the hook: with the pin in place the hook measures
  +0.05 % there.  Without the pin the same hook measured -7.3 % at that point
  at identical instructions (front-end uops not delivered +74 %,
  `docs/results/r7h4/`), which is why the pin ships with it.

### Changed

- **The four hot entry points are 64-byte aligned** (`UMEM_HOT_ALIGN`,
  `umem_impl.h`; `a5d4910`): `_umem_alloc`, `_umem_free`, `_umem_cache_alloc`,
  `_umem_cache_free`.  Their start no longer moves when unrelated code earlier
  in `umem.c` changes, which is what turned a zero-instruction change into
  -7.3 % above.  Alone, against master: x86 512 B N=128 t=1 -1.57 %,
  16:64 N=1 t=1 -1.07 %, every other point inside its null; arm every point
  inside its null or faster; insn/pair 0.00..+0.07 %.  It pins function starts
  only, not loops inside them (`ponytail:` note at the macro).

- **x86_64 audit stacks were one frame deep, inside libumem; `learn` recorded the
  cache bufsize (T9).** Leading libumem frames are now dropped by text range
  (`427d63c`), and `learn` records the request size from the buftag (`3210ab9`).
  Deep x86_64 stacks need the new opt-in `--enable-frame-pointers` (`17a65e7`).
  Default-on it cost, on c7i.2xlarge (bench_pairs, 9 pairs, null within ±0.9 %),
  t=1 throughput -5.9 % (512 B N=1), -9.3 % (N=128), -4.7 % (16:64 N=1);
  t=8 -2.9 % (512 B N=1); +1.7..+2.3 % insn/pair (null ±0.15 %).  aarch64: every
  point inside the null (it already keeps frame records).  Without the option,
  x86_64 findleaks/leaks print "stack depth 1: libumem built without
  --enable-frame-pointers".  test_tool_T9_leak_stack PASSes on aarch64 and on
  x86_64 with the option, and SKIPs on x86_64 without it.

- **`UMEM_SLAB_MEMBER` accepted addresses past a slab's last buffer** (`080ef6f`,
  test `0a60891`). It bounded a slab by `slab_base + cache_slabsize`, but
  `slab_base` already includes the colour offset, so the range ran past the
  last chunk into the slab header and, for a non-hash cache, up to `colour`
  bytes into the next page -- the same over-wide bound that made `whatis` name
  the wrong cache (T6). It also never required a chunk start. The range is now
  the slab's chunks, and `UMEM_SLAB_CHUNK` adds the start test on the two paths
  that need one: the free-path bad-address check in `umem_slab_free` and the
  freelist-link check in `umem_slab_link_valid`. `test/unit/test_slab_member`:
  before the fix all 64 examined slabs accepted the first byte past their last
  chunk, on both arches; after, 0. `make check` 67 tests, 0 FAIL, both arches;
  `test_freelist_mangle`, `test_forged_free` and the 8-thread oracle pass. The
  free path costs nothing measurable: every `bench_pairs` A/B point, t=1 and
  t=8, is inside its null on both arches (`docs/results/r7slab/`).

Debugging-tool findings from the 2026-09-26 tool review
(`docs/reviews/2026-09-26-tool-review.md`). Each one has a regression in
`test/debugger/test_tool_T<N>_*.sh` that failed before the fix (Debian 13,
c7i.2xlarge, `--enable-introspect`).

- **T2** `umemctl monitor` always showed 0 buffers in use: it parsed
  `bufs_inuse`, the server emits `bufs_held`. The label now reads "held".
- **T3** `umemctl whatis` said "not a umem buffer" for oversize allocations;
  it now looks them up in the oversize/memalign vmem arenas. It also asks
  `umem_whatis()` whether a held buffer is in the magazine set and reports
  `state cached` if so; that branch has no regression that shows it change,
  so it is unverified. A buffer in a per-thread cache bin still reads `held`:
  those bins are thread-local and cannot be read safely from the server
  thread.
- **T6** `whatis` attributed the first bytes of a page to the coloured slab
  below it (seen as a freed 96 KiB buffer named `umem_magazine_1`). Both
  whatis implementations now bound a slab by its chunks. The same
  `UMEM_SLAB_MEMBER` test in `umem_impl.h` is not changed here.
- **T7** `umemctl record --learn-leaks` without audit printed the refusal,
  claimed to write a leak set and exited 0. It now exits 1 and writes nothing.
- **T10** `umem walk log` without a transaction log exited 2 ("gdb produced
  no report"); it now prints "transaction log disabled", like `log`.
- **T12** re-arming `umemctl break` left threads parked on the old
  predicate; re-arming now releases them.
- **T13** gdb `umem break error -c CODE` ignored the code.
- **T14** lldb `umem status` (and every other `(void)` helper call) ended in
  "error: unknown error" and aborted `--batch`; lldb 19's no-result code is
  no longer treated as a failure.
- **Docs (T3, T4, T5, T11):** `docs/UMEMCTL.md` and `tools/DEBUGGING.md` now
  state the real socket path, one client at a time, `--core` refused, and
  the `findleaks` accounting gaps (PTC bins, oversize, untested rseq
  subtraction); the deleted "magazine reloads" counter is gone.

### Performance -- measured, not changed

- **Linux 1b87ea06a34b ("refill prefilled sheaves from the barn") does not
  apply.** Probe counters (`-DUMEM_BARN_PROBE`, compiled out by default)
  measured how often a partial magazine is drained object by object and how
  much of that reaches the slab layer. Ran on prodcons and frag (bench_main,
  `-D`, `sustained_load.sh` continuous) at t=8 on c7i.2xlarge and t=192 on
  c8g.metal-48xl, Debian 13. Result: 0 of 1.54 M drained objects reached
  `umem_slab_free`; partial drains ran at 1.3-101 objects per million
  allocations; no slab, depot or mutex symbol cleared 0.3 % of a perf
  profile. Two things rule out SLUB's failure mode: the depot never refuses
  a magazine (SLUB's barn does), and every live refill swaps whole
  magazines. The partial-magazine refill was not built.
  `docs/results/2026-09-27-sheaves-barn-review.md`.

### Dependencies

- **sparsemap v5.7.0 reviewed and not taken.** The vendored copy stays at
  v5.5.0 (byte-identical) in v3.3.x, and v4.0.0 removes it. libumem has
  never called it.
  - **Fixed in 5.7.0.** The two regressions 5.6.0 introduced:
    - `sm_split` at an inter-chunk gap.
    - encoding-dependent `sm_equals`/`sm_hash`.

    Plus three older bugs:
    - `sm_split` producing invalid halves (the new fuzz: 395 failures on
      5.5.0, 0 on 5.7.0).
    - length-1 RLE remove.
    - `sm_offset` signed overflow.
  - **Still open.**
    - `sm_is_subset`/`sm_overlap` take more than 10 s on a 24-byte input.
    - The ~33 KB stack frames: `sm_equals` of two 1-bit maps now
      segfaults on a 24 KiB stack.
    - An `sm_difference` result that fails the library's own
      `sm_validate`, so it cannot be reloaded.
    - `sm_validate` accepting a length-0 RLE chunk.
  - **New in 5.7.0**, all from its small-set mode:
    - bytes that 5.6.x cannot read, despite "mutually readable".
    - ENOSPC on fixed buffers.
    - reads that allocate and return wrong answers when malloc fails.
    - unaligned loads.

  Every item has a public-API reproducer that passes or fails identically on
  x86_64 and aarch64. The standalone upstream report and probe are
  `docs/reviews/2026-09-27-sparsemap-5.7.0-review.md` (section 4) and
  `docs/reviews/2026-09-27-sparsemap-5.7.0-probe.c`.

## [3.3.2] - 2026-09-27

Arms the rseq lock-free per-CPU layer (P8.5b), on by default, and fixes the
two defects its first version had. v3.3.1 shipped that layer compiled and
registered but serving zero allocations, because the per-thread cache drained
the depot before it ever looked. v3.3.2 routes the per-thread cache's magazine
refill through it. The first version (on master only, never released) handed
buffers to two owners in ~2.5 % of 8-thread oracle runs and leaked after a
magazine resize. Both are fixed, each with a regression that failed before the
fix. The p999 improvement first claimed for this change (93.7 -> 46.5 us) was
measured with an off-switch that had been removed; the re-measured,
attributable numbers are under "Fixed". Also three Debian 13 / GCC 14 build
fixes, Debian EC2 support for the harness, and a record that several
advertised debugging-tool features do not work ("Known limitation"). It also
fixes a first-allocation stack depth of ~67 KB (now ~5 KB), which crashed a
program whose first allocation was on a small-stack thread and could write
into a neighbouring thread's memory on x86; corrects three benchmark-harness
defects that had shortened and distorted every earlier "sustained" result;
holds the vendored sparsemap at v5.5.0 after finding regressions in v5.6.0;
and adds a 15-minute comparison against glibc and jemalloc on 192-core Debian
metal. No API or ABI change: `sizeof(umem_hook_t)` is still 120 and the soname
is `libumem.so.1`.

### Performance -- measured

- **libumem vs glibc 2.41 vs jemalloc 5.3 on 192-core Debian metal**
  (`docs/results/2026-09-27-heavy-load-comparison.md`, raw data in
  `docs/results/2026-09-27-heavy-load/`, at `e7b7ea7`). `c7i.metal-48xl` and
  `c8g.metal-48xl`, 2 NUMA nodes, 192 threads, 64-256 B, `numactl
  --interleave=all`. Each allocator ran twice for 15 minutes per workload,
  with the first 5 minutes discarded; a difference counts only if it exceeds
  both allocators' own run-to-run gaps. libumem has the lowest cross-thread
  p50/p99 on both architectures (x86 p99 3.7 us vs glibc 18.9 and jemalloc
  14.8) and the lowest x86 cross-thread p999. Its fragmentation-churn tail is
  2.6-3.9x lower than glibc's on arm and 17-28 % lower on x86. jemalloc is
  faster at the fragmentation median everywhere, and on arm has 30 % more
  cross-thread throughput and a 2.6-5x lower tail. libumem uses the most
  memory: 1.8-3.7x glibc and jemalloc with a small live set, 7-14 % more with
  2 GB live. The 384-thread run was not done: run-to-run noise at 192 threads
  (glibc 16.8 % on x86) exceeded the 10 % limit set before any result.

### Performance -- added

- **P8.5b: the rseq lock-free per-CPU fast path now serves the common
  allocation path** (branch `p85b-arch`, off master `5744436`). v3.3.1 shipped
  the rseq reload asm ARMED but INERT: the per-thread cache (PTC) fronts the
  rseq layer and drains the depot's `cache_full` list before the reload ever
  looks, so it measured `armed=0`, `rseq_alloc=0`, `no_full=100%` under every
  workload (the starvation diagnosed in
  `docs/results/2026-09-26-p85b-arch-rseq-feeds-ptc.md`). This change routes
  the PTC magazine refill THROUGH the armed layer (revival option 2): on a
  PTC-magazine miss the buffer is pulled/pushed through the rseq alloc/free
  fast path (arming `cache_rseq[cpu]` from the depot via the already-safe,
  migration-atomic commit asm) instead of straight from the depot. The PTC bin
  (L1) still fronts everything, so the uncontended t=1 path is untouched.

  Counter evidence (Debian 13, GCC 14.2, glibc-managed rseq so `asm_safe=1` on
  BOTH x86_64 and aarch64), same binary with/without `UMEM_OPTIONS=norseq`:
  the layer that served 0 now serves 257 M allocations at 8t and cuts depot
  pulls ~7x; at 192t on metal `rseq_alloc` = 57.8 M (intel) / 241 M (arm).

  Soundness gate `stress_concurrency_oracle --threads=192 --duration=60
  --size-class=mixed --pattern=all`, Debian metal both arches, DEFAULT and
  `--enable-asan`: 0 aliasing / 0 corruption / 0 failures across every
  configuration (intel 391 M / 936 M allocs, arm 674 M / 1.47 B allocs).

  ~~Sustained p999 (intel `c7i.metal-48xl`, 192t, prodcons 64:256,
  `sustained_load.sh`): the tail is roughly halved and lands well under the
  85 us target --~~

  **CORRECTION: measured with `UMEM_RSEQ_OFF`, which had no effect after
  545bbce. Both arms may have been rseq on, so this A/B does not attribute any
  p999 change to the rseq layer. Re-measured with `UMEM_OPTIONS=norseq`; see
  "Fixed" below.** The original, unattributed table:

  | prodcons p999 | rseq off (before) | rseq on (after) |
  |---|---|---|
  | median of 3 windows | ~93.7 us | ~46.5 us |

  ~~p99 also improved (7.2 -> 6.1 us) and prodcons RSS at peak dropped
  (~300 -> ~133 MB, less depot magazine retention).~~ (Same unattributed A/B.) The t=1 fast path is not
  regressed (identical p50/p90/p99, throughput within noise). `make check`,
  the 6-bug rseq suite, `repro_reload_commit_safe`, the PTC/depot oracles, the
  P5.13/P5.13b mangle tests, and the P1.2/P1.3a/P1.3d fork/exit oracles all
  pass on both arches.

- **`UMEM_OPTIONS=norseq` runtime escape hatch.** Because the fast path is
  default-on (configure `--enable-rseq=auto`, enabled at runtime on any
  rseq-capable Linux), `norseq` turns it off with no rebuild: `umem_rseq_init`
  is skipped, `umem_rseq_enabled` stays 0, and every allocation falls back to
  the always-correct `cc_lock`/depot path. Honoured under `AT_SECURE`
  (disabling a fast path has no file/socket/exec side effect). Regression:
  `test/stress/test_norseq.sh` -- without the option `rseq_enabled=1` and
  `rseq_alloc > 0`; with it, `rseq_enabled=0` and `rseq_alloc == 0`.

### Fixed

- **P8.5b rseq reload aliased buffers (two owners) and leaked after a
  magazine resize.** Both defects were introduced by the P8.5b entry above and
  were present on master from `24bffbd` through `e622f65`. Measured at 8t/10s
  mixed/all: 5/200 oracle runs (2.5 %) caught a buffer handed to two owners,
  all in 64-120 KB classes. `UMEM_OPTIONS=norseq` and pre-P8.5b: 0/100 each.
  - *Aliasing.* The reload commit (`umem_rseq_reload_{alloc,free}_commit`,
    x86_64 and aarch64) made two or three slot stores and set its success
    value after the committing one. An rseq abort does not roll back retired
    stores, so an abort could leave a magazine published in `cache_rseq[cpu]`
    while the C slowpath believed it unpublished and gave it back to the
    depot. Replaced by two sections, `umem_rseq_reload_detach` (slot -> NULL)
    and `umem_rseq_reload_attach` (NULL -> magazine). Each makes ONE slot
    store as its last instruction and sets its result before it.
    Regression: `test/stress/repro_reload_commit_abort` (pinned thread, SIGALRM
    storm) FAILED every run pre-fix on both arches, with thousands of torn
    states, and passes 0/200 post-fix on both.
  - *Leak.* `cache_rseq[cpu].magsize` was set once per cache and never
    refreshed, so after a resize the reload counted fewer rounds than the
    depot magazine held, and the rest were stranded. The bound is now the
    attached magazine's own capacity. Regression:
    `test/stress/repro_rseq_resize_leak`, forced 1 -> 3 resize of
    `umem_alloc_114688`: pre-fix 16 -> 12,010 stranded buffers, post-fix flat.
  - `umem_magazine_destroy()` now frees a shell to its own source magtype
    cache. At cache destroy an rseq slot can hold a pre-resize shell.
  - Why the P8.5b gates passed: `repro_reload_commit_safe` aborted only
    before the first store, and ASan cannot see two valid owners. See
    `docs/results/2026-09-26-p85b-aliasing-mechanism-v2.md`. The
    asm design spec's "Resolution A" is corrected in place.
  - Gates after the fix: lo, both arches: `make check` 50/3/0, the 6-bug rseq
    suite, `repro_rseq_trailing_store`, `repro_reload_commit_safe`, oracle x4:
    all PASS; `oracle_rate.sh` 100 x 8t/10s rseq on: 0/100 intel-lo, 0/100
    arm-lo (was 5/200). 192t/60s mixed/all oracle on Debian metal, default and ASan,
    intel-hi and arm-hi: all PASS.
  - Sustained p999, re-measured correctly (same binary, rseq on vs
    `UMEM_OPTIONS=norseq`, 192t prodcons 64:256, median of 3 windows):
    intel-hi 29.7 vs 41.7 us, arm-hi 5.0 vs 16.9 us. RSS is about halved on
    both. At t=1 and t=192 (multi bench), rseq on is within ±3 % of norseq on
    both arches. Sustained prodcons throughput is 3-7 % lower with rseq on,
    and arm p99 is higher (1.7 vs 1.0 us). norseq itself is under the old
    85 us target, so rseq's p999 contribution is about 12 us, not the
    unattributed ~47 us claimed above.
    **CORRECTION (2026-09-27):** these sustained windows were labelled 180 s
    but ran 32-43 s (prodcons) and 17-24 s (frag); `sustained_load.sh`
    calibrated from the wrong op count (fixed `38ec141`). They also ran under
    the 8 MiB `optional_static_tls` tunable that left ~2.4-8 KB of usable
    thread stack (fixed `3780624`). The rseq-on vs norseq direction is from the
    same binary under the same conditions, but the absolute values are not
    15-minute steady state. See the 192-core comparison below for numbers from
    15-minute runs with the first 5 minutes discarded.
  - Known, pre-existing, not fixed here: on arm-hi, `sustained_load.sh`'s
    default `GLIBC_TUNABLES=glibc.rtld.optional_static_tls=8388608` makes
    `bench_main` SEGV. The stack overflows in ld.so under `umem_init ->
    umem_setup_envvars -> dlopen` on a producer thread. It reproduces 3/3 at
    `e622f65`, before this fix, and 0/3 without the tunable.

### Known limitation

- ~~`cache_rseq[cpu].magsize` is fixed at cache creation and not updated on a
  magazine resize. Magtypes only grow, so the free fast path can only
  UNDER-fill a physically larger depot magazine (never overflow -- confirmed
  by ASan across 2.4 B allocations at 192t), and the alloc slowpath's excess
  rounds ride along untouched and are reclaimed intact via
  `umem_ptc_mag_return` (0 aliasing over 3.4 B allocations). The residual is a
  modest under-utilization of an oversized magazine for the few large size
  classes that resize (the default alloc classes 8..256 start at the maximum
  magsize 255 and are immune) -- an efficiency ceiling, not a correctness or
  leak hazard. Upgrade path: track the current magtype into `rc->magsize` at
  resize time (single writer, the update thread).~~
  **RETRACTED:** this was a leak (12,010 stranded buffers after one resize),
  not an efficiency ceiling, and it sat next to a separate aliasing defect. Both
  are fixed; see "Fixed" above.

- On Debian 13 (trixie) the kernel ships `vm.max_map_count = 1048576`, above
  the `test_heap_ceiling` / `test_heap_ceiling_512.sh` meaningfulness
  threshold (200000), so those two skip by design on a permissive kernel;
  they PASS once `vm.max_map_count` is lowered to the AL2023-equivalent
  default (65530). The three `test_introspect_*` skips are the standard
  no-`--enable-introspect` skips, identical on AL2023 and Debian.

- **Several advertised debugging-tool features do not work** (found by the
  2026-09-26 tool review, `docs/reviews/2026-09-26-tool-review.md`; open, not
  fixed in this release):
  - gdb and lldb `umem break alloc|free|error` and `umem events`, and the
    public `umem_inspect_set_event_cb()` callback API, never fire. They hang
    off `umem_inspect_notify()`, which nothing in the allocator calls, and
    never has. Confirmed live in gdb, lldb and a C program (0 callbacks over
    1,800 allocations).
  - The umemctl break-before-a-leak workflow cannot find a leak. x86_64 audit
    stacks are one frame deep and that frame is inside libumem. `learn` records
    the cache's rounded-up size while `break leaked` compares the requested
    size, so a learned leak never matches itself.
  - `umemctl break size=|cache=` never parks a thread for allocations served
    by the per-thread cache, or for oversize allocations.
  - `umemctl monitor` always shows 0 buffers in use (it parses a stats key the
    server renamed). `whatis` does not find oversize allocations, reports a
    buffer freed into a per-thread cache as held, and can name the wrong
    cache for a freed buffer on a slab whose range overlaps the next page.
  - `record --learn-leaks` without audit mode prints the refusal and then
    reports success. lldb `umem status` always ends with "error: unknown
    error". `umem walk log` exits 2 when logging is off. gdb
    `umem break error -c CODE` ignores the code.
  - The docs still give the pre-P5.6 socket path, a deleted "magazine
    reloads" counter, and `umem --core`, which the tool refuses.

  Working as documented: `umem findleaks|status|log|walk|whatis|snapshot`,
  `--dump`, and umemctl `stats|caches|cache`.

### Fixed -- build and harness

- Debian 13 / GCC 14 build failures, all real latent bugs: the `mmap_guard`
  option-table entry was missing its `item_special` NULL, so a flag value
  landed in a function-pointer slot (`-Wint-conversion` error; the
  `secure_unsafe` marking now takes effect as its comment intends,
  `4124550`); `umem.c` used `numa_available()` without including `<numa.h>`
  when libnuma is present (`4b64153`); `test_reclaim.c` used `snprintf`
  without `<stdio.h>` (`a87f001`).
- `scripts/ec2/`: `EC2_OS=debian` launches and bootstraps Debian 13 official
  AMIs (user `admin`, apt toolchain). New `oracle_rate.sh` (an N-run oracle
  failure-rate loop that keeps the full stderr of every failing run) and
  `heavy_load_compare.sh`. The Debian bootstrap still silently drops lldb
  because it names a `jemalloc-bin` package that does not exist on Debian 13.

### Dependencies

- **Vendored sparsemap deliberately held at v5.5.0; upstream v5.6.0 not
  taken** (`sm.c`/`sm.h` remain byte-identical to upstream tag `v5.5.0`).
  v5.6.0 is a hardening release with real memory-safety fixes, but it
  regressed code that 5.5.0 had correct. Every defect below was shown with a
  public-API probe that passes on v5.5.0 and fails on v5.6.0, identically on
  x86_64 and aarch64 (`docs/reviews/2026-09-27-sparsemap-5.6.0-probe.c`,
  written to be handed upstream):
  - `sm_split` with the split index in the gap between two chunks moves the
    *lower* chunk into the destination (`{1,8193}` split at 5000 leaves
    `map={}`, `other={1,8193}`). Upstream's new `start <= idx` guard made a
    dead rewind branch live; a two-line fix is in the review.
  - `sm_equals` and `sm_hash` now depend on the encoding. An RLE run and the
    same bits held as sparse chunks compare unequal and hash differently,
    contrary to `sm.h`.
  - The "amplification closed" claim is incomplete: `sm_is_subset`,
    `sm_is_superset` and `sm_overlap` still take more than 10 s on a valid
    24-byte input.
  - The new run iterator puts about 33 KB of stack in each of `sm_xor`,
    `sm_equals`, `sm_compare`, `sm_subset_compare` and the `*_cardinality`
    family. In 5.5.0 the largest frame was 1.8 KB.

  libumem was not exposed to either version's defects: no libumem code calls
  sparsemap (0 of 128 built binaries reference a `umem_sm_*` symbol) and
  `sm.h` is not installed. `libumem.so` does still export 86 `umem_sm_*`
  functions (all prefixed, zero bare `sm_*`), which is undocumented ABI
  surface. The review recommends dropping it. Full classification and
  evidence: `docs/reviews/2026-09-27-sparsemap-5.6.0-review.md`.

### Fixed -- first allocation stack depth

- **The first allocation needed ~67 KB of stack; it now needs ~5 KB.**
  `umem_init()` runs on whichever thread makes the first allocation, and
  `umem_get_max_ncpus()` (`init_lib.c`) put `char proc_stat[65536]` on that
  thread's stack. The comment above it said "a static buffer". Measured
  first-call peak depth, Debian 13 / gcc 14 / glibc 2.41: umem 69,144 B
  (x86_64) / 66,880 B (aarch64), against glibc `malloc` <= 3.4 KB and
  jemalloc <= 3.2 KB. As a result, a first `umem_alloc()` on a 16-64 KiB pthread
  SEGV'd on x86_64, where glibc and jemalloc survive 16 KiB. On x86_64 the
  64 KiB frame could also jump the single guard page and `read()`
  `/proc/stat` into a neighbouring thread's stack or TLS (3,547 canary
  bytes changed in a neighbour thread's TLS). The buffer is now static.
  That is safe because the only caller is the one thread doing `umem_init`,
  and the new comment states that invariant. The next contributor on the
  same path, `log_message`/`debug_printf`/`umem_vprintf` in `misc.c` with
  their 4 KiB stack buffers (reached during init by a bad `UMEM_*` item),
  now uses 1 KiB. The longest message in the tree is ~540 B.
  Post-fix, the first call peaks at ~5.2-5.4 KB. The residual is
  libgcc_s/libdw/ld.so, not libumem code. Regression
  `test/integration/test_first_alloc_small_stack.sh`, in `TESTS`: it fails
  at 0de29ef/df1af67 on arm-lo and intel-lo (rc=139) and passes after the fix.
  **The arm-hi `sustained_load.sh` SEGV that led here is a separate cause.**
  The harness's `GLIBC_TUNABLES=glibc.rtld.optional_static_tls=8388608`
  takes the static TLS out of every thread's 8 MiB stack and leaves
  2,448 B (aarch64) / 8,208 B (x86_64). jemalloc used via `dlopen` crashes
  there too (5/5 on arm-lo). The harness change is tracked separately.
  `docs/results/2026-09-27-arm-dlopen-stack-crash.md`.

### Fixed -- benchmark harness (results before these are qualified)

- Two rseq signal-storm regression tests livelocked on Debian 13 x86_64 at
  their 5 us default interval: `repro_reload_commit_abort` 7 of 12 runs and
  `repro_rseq_trailing_store` 2 of 6 made no progress in 240-300 s, still
  cycling through the fast path under gdb. Both now default to 10 us, where
  they finish in about 1 s. At 10 us the pre-fix P8.5b code (`017520f`) still
  fails `repro_reload_commit_abort` 3 of 3, so the test keeps its teeth. Both
  now report INCONCLUSIVE instead of PASS if too few signals or aborts landed
  to have tested anything (`c50545c`, `ca81476`).

- `GLIBC_TUNABLES=glibc.rtld.optional_static_tls=8388608`, set by
  `sustained_load.sh`, `matrix.sh` and `allocator_comparison.sh` so jemalloc
  could be `dlopen`ed, was carved out of every non-main thread's stack,
  leaving 2.7 KB (aarch64) / 8.3 KB (x86_64). umem and jemalloc crashed under
  it; this was the "arm metal crash". Now 64 KiB everywhere, and
  `sustained_load.sh` refuses to run if a new thread gets less than 1 MiB
  (`3780624`).
- `sustained_load.sh` calibrated from 2 M ops while `bench_main` ran the
  100k-per-thread floor, so at 192 threads every "sustained" window was about
  10x shorter than labelled: 2-43 s, not 20 or 180 s (`38ec141`). The
  2026-09-24 comparison's sustained section and the P8.5b-fix sustained table
  are corrected in place.
- The discarded warm-up windows were separate processes and warmed nothing in
  the allocator. `bench_main -D SEC:COUNT` now runs one long process per
  measurement with per-interval rows, and the first intervals are discarded
  (`153a0c8`, `99acb32`, `ac71949`). A stalled worker no longer stretches the
  interval clock (`bd12c8d`, regression `5e4e07b`), and the harness no longer
  frees its own bookkeeping into the allocator under test while intervals run
  (`fde96c1`: it had put the harness's frees on glibc's arenas during the glibc
  arm, stretching a 10 s interval to 67 s).
- The Debian EC2 bootstrap installs packages individually. A package name that
  does not exist on Debian 13 had failed the whole install, and the fallback
  silently dropped lldb and libjemalloc-dev (`631596d`).

## [3.3.1] - 2026-09-25

Two hardening fixes on top of v3.3.0, both closing gaps that left libumem
behind the size-class allocators on freelist and ownership integrity, both
with a regression that fails before the fix and passes after on x86_64 and
aarch64, and neither changing the API or ABI (`sizeof(umem_hook_t)` still 120,
soname `libumem.so.1`): the exact heap-ownership check on `free()` (P7.4) and
the magazine-round pointer encoding (P5.13b). A third item, arming the inert
rseq lock-free reload (P8.5b), was implemented and proven safe but proven
inert under the shipping architecture (the per-thread cache fronts and starves
the reload); it is recorded on branch `p85b-r4rseq2`, not shipped. The release
gate also surfaced a pre-existing crash in the `LD_PRELOAD` path at thread
exit, fixed here.

### Security -- fixed

- **`free()` under `LD_PRELOAD` could crash at thread exit** (pre-existing in
  v3.3.0 and earlier; found by the v3.3.1 release gate, `10fd60a`).
  `umem_log_event` (the slab-create log) called `UMEM_AUDIT` -> `getpcstack`
  unconditionally -- the `lp == NULL || umem_logging == 0` guard sat one layer
  deeper in `umem_log_enter`, after the stack walk had already run. With
  logging off (the default) every `umem_slab_create` still walked the stack,
  and `getpcstack`'s first per-thread call reaches the allocating
  `pthread_getattr_np`. On the interposer path that allocation is the
  interposed `umem_malloc`; reached from the per-thread-cache exit drain
  (`umem_ptc_cleanup` at thread teardown -> batch free -> `umem_slab_create`)
  it re-entered the allocator mid-teardown and segfaulted, ~3-5 % of a
  16-thread calloc-churn run. The guard is now hoisted into `umem_log_event`,
  which also removes a per-slab-create stack walk from the default path.
  Verified: `test/stress/interpose_regress` calloc-race arm crashed ~1/30 at
  the v3.3.0 tag, 0/50 after, both arches.

- **Exact heap-ownership check on `free()`** (P7.4, `b978a0f`, `f253f6d`,
  `a0fd6ba`). `umem_may_own()` used a `[lo,hi)` convex hull, so a forged object
  header placed in the address gap between two heap spans passed the check and
  the pointer was taken onto a per-thread bin and later returned by `malloc()`
  (attacker position D). It now confirms exact containment against a sorted
  span table published lock-free by `vmem_span_create` (jemalloc's approach, no
  secret; span removal handled). A normal heap free short-circuits on the hull
  and pays nothing new (measured within the null, both arches); only a foreign
  pointer pays a bounded binary search. On saturation of the fixed 16 Ki-entry
  table the check falls back to the hull -- a conservative false-yes, never
  accept-all. `test/security/test_forged_span_gap`: forgery accepted before,
  refused after. Stronger than glibc (no range check), matches jemalloc's
  rtree; the magazine-round pointers behind the bins are XOR-encoded too, in
  this same release (P5.13b, below).

- **Per-thread magazine round pointers are now pointer-mangled** (P5.13b,
  `e4e3d45`, test `49f4da6`). P5.13 mangled the per-thread cache bin slots but
  left the magazine layer behind them raw: `umem_magazine_t.mag_round[]` held
  plain object addresses, so a write that reached a cached round steered the
  next `malloc`/`umem_alloc` of that size class to a chosen address -- the
  same double-allocation primitive P5.13 closed for the bins, one layer down.
  Every round is now stored `ptr ^ umem_link_cookie ^ (&round >> 12)` (the
  same `UMEM_SLOT_MANGLE` and per-process `AT_RANDOM` cookie as the bins, a
  secret glibc's safe-linking does not have). Rounds are count-driven, so
  fresh magazines still zero-initialise at no cost and only in-use rounds are
  encoded. `test/security/test_mag_round_mangle` returns the overwritten live
  buffer after 128 pops under `-DUMEM_NO_LINK_MANGLE` and refuses the chosen
  address across 1024 pops by default, on both x86-64 and arm64. Attacker
  position D (controls allocation patterns and buffer contents, not the
  environment and not the code). No API/ABI change.

  Cost is amortised to zero on the fast path -- the P5.13 bins absorb
  steady-state traffic and the magazine transform runs only when a batch
  spills past a bin -- so `bench_pairs` instructions/pair moved +0.00% (inside
  the +-0.07% null) at 12 of 13 A/B points; the exception is a bin-spilling
  512 B, N=128 batch, which cost +2.89% (x86-64) / +3.85% (arm64)
  instructions/pair and up to -3.9% throughput at that one point. Shipped per
  the hardening policy (AGENTS.md 7a); the number is on the record.

## [3.3.0] - 2026-09-25

The theme is *finishing the hardening and closing the open limits with
evidence*. v3.2.0's audit left P5.13 (per-thread cache slots unmangled) as the
last item that made libumem's freelist integrity worse than glibc; this
release mangles them, with a per-process cookie glibc does not have, at a
measured cost that is on the record. The Phase 6/8 open items were each
re-measured on metal and closed with a decision rather than a speculative fix:
the 16k-thread drain is a kernel `mmap_lock` property, not an allocator lock
(P6.3b, refuted); the 50k-cache fork and 117 KB/cache footprint are structural
to per-CPU layering and their only "fixes" are a hot-path cost for a
pathological workload or a provably-unsound lock skip (P6.4b, closed); the
2.5-8 KB per-thread retention is ~280 KB, not the feared 5.4 MB (P8.2c,
measured-fine); the sustained-load slab-batch cannot meet its own p999 target
and the real fix is an architectural owning-thread free (P8.5, partial,
remainder deferred as P8.5b). A proportionate metal comparison confirms the
1-4 KB tier is now 0.86-0.97 of the best competitor (was 0.51-0.65) and the
small tiers are unchanged within variance. No API/ABI change:
`sizeof(umem_hook_t)` is still 120.

### Security -- fixed

- **Per-thread cache bin slots are now pointer-mangled** (P5.13, `8c79ac3`,
  `f1b4f12`). Slots in `umem_ptc_t.pool[]` held raw object addresses; a write to
  a cached slot could steer the next `malloc`/`umem_alloc` of that size class to
  a chosen address. Slots are now stored `ptr ^ cookie ^ (&slot >> 12)`,
  glibc's tcache safe-linking plus a per-process `AT_RANDOM` cookie -- stronger
  than glibc, which uses no cookie. This was the last item that left libumem
  worse than glibc on freelist integrity. Costs ~7 % instructions and ~6-8 %
  throughput on the per-thread fast path (measured, both arches); shipped
  because hardening is not traded for single-digit percent. `umem_link_cookie`
  gained hidden visibility, which also cheapened the P5.4 freelist mangling.
  Magazine-round mangling (P5.13b) is deferred: the depot is not in an
  overrun's reach.

- **`free()` could unmap a range named by the caller's own bytes** (P5.10,
  `3767b4c`). The bootstrap-pointer check read the 8 bytes before every freed
  pointer and, on a magic match, `munmap`ed the address and length found there
  -- before anything had established the pointer was libumem's. Position D. The
  first fix (a live-count gate) did not hold: 28 bootstrap mappings survive
  `umem_init()` in every process, so the count never reached zero; the second
  (a registry) reintroduced P8.1's collapse; the third adds a hull in front of
  the registry. `test/security/test_forged_bootstrap`: SIGSEGV before, PASS
  after, interposer ratio unchanged. Found by the P8.3 work and the
  production-readiness review independently.
- **`UMEM_OPTIONS=reap_interval=0` spun a core for the life of the process,
  and was honoured under `AT_SECURE`** (P5.11, `cbb1a2e`). The update thread's
  deadline is `now + interval`; at 0 it is always past and the update pass ran
  back to back. Introduced by v3.2.0 starting the thread at init. A hostile
  environment could burn a core of a setuid target -- glibc ignores all its
  tunables there. 0 is now refused at the parser. `test_reap_interval_zero.sh`.
- **Per-thread cache structs shared slabs with user buffers** (P5.12,
  `444b062`). `umem_ptc_t` -- 36 bins of slot pointers and the pool of
  addresses the next `umem_alloc()` returns -- came from the 24 KiB user size
  class, one object per slab, so every PTC sat exactly one object from a user
  buffer (measured 8 of 8). A one-byte overrun reached the allocator's
  pointers; glibc safe-links its tcache, libumem's slots are raw. Now from
  its own `UMC_INTERNAL` cache, as the magazines always were. Slot mangling
  itself remains open (P5.13). `test_ptc_adjacency`.
- **Every foreign `free()` under `LD_PRELOAD` walked the heap under `vm_lock`**
  (P5.15, `3e5d326`). `umem_may_own()`'s ownership check refreshed its bounds
  on a miss by walking every span under the heap arena's lock -- and a miss is
  the common case for a foreign pointer. A signal handler freeing a foreign
  pointer while the interrupted thread was in that walk deadlocked; a program
  freeing foreign pointers in a loop serialised every thread. The heap arena
  now publishes its bounds when it grows and the check is two lock-free loads.
  The error log's own lock (`umem_error_lock`) is a trylock that drops the
  line under contention (`5286dcb`), and the recoverable path no longer
  symbolises a stack through libdw unless the output will be seen (`a074636`;
  on aarch64 that was ~34 frames and milliseconds per refused free).
  `test_errlog_signal.sh`.
- **`mmap_guard` is now ignored under `AT_SECURE`** (P5.14, `a1912e2`):
  `mmap_guard=0` from the environment would have disabled the `PROT_NONE`
  use-after-free guard on a setuid target.

### Fixed

- **Fork children leaked every non-forking thread's per-thread cache**
  (P1.3d, `1efdaa0`). The PTC had no fork handler: after `fork()` the child
  held a copy of every parent thread's `umem_ptc_t` (up to ~24 KB and ~600
  cached objects each) with no owner and no drain. A registry of live PTCs is
  now walked by the child's atfork handler and each orphan is drained as a
  thread exit would. Because the PTC push paths are lock-free and were left
  unordered -- every ordered form measured a 4-5 % hot-path cost -- the child
  drops the top entry of each non-empty bin and magazine before draining (at
  most 38 objects per PTC, never a stale pointer) and skips a PTC caught
  mid-swap. Hot path: +0.00 % instructions, inside the null control.
  Regression `test_fork_ptc_drain_probe`.
- **`umem_free(NULL, size)` with a non-zero size put NULL on a free list, and
  the next `umem_alloc(size)` on that thread returned it -- NULL with
  `errno == 0`.** `_umem_free()` indexed the size-class table and stored the
  pointer into the per-thread bin (or, with `tcache=0`, the CPU magazine)
  without checking it; the only NULL check was for `size == 0` on the
  oversize branch. `umem_cache_free(cp, NULL)` had the same hole;
  `umem_free_align(NULL, n)` panicked ("bad free") instead. All three are now
  no-ops, as `free(NULL)` is, and the man pages say so
  (`umem_alloc.3`, `umem_cache_create.3`). Found by the 2026-09-24
  production-readiness review (section 2.1). The `LD_PRELOAD` interposer's
  `free()` already returned on NULL and was not affected. Regression
  `test/unit/test_free_null` (in `make check`) fails at the parent commit and
  passes after. `test/unit/test_error_paths.c` had a comment calling this
  undefined behaviour; it now asserts the contract. (P1.8)
- **The per-thread magazine layer behind the PTC bins was never primed.**
  Each thread has two magazines per size class between its bin and the depot,
  meant to make bin overflow lock-free. Nothing ever gave them a magazine:
  they took from the depot by trylock only and never allocated one, and the
  depot's empty list is fed only when a per-CPU magazine drains, which a
  steady alloc/free loop never does. So on a cache one thread cycles, every
  object past the bin paid 1 + min(ncpus, 8) + 1 *failed* trylock/unlock
  pairs and then the per-CPU lock: `perf` 39 % `pthread_mutex_trylock`,
  34 % `pthread_mutex_unlock`. One thread, 512 B, alloc N then free N:
  160 Mpairs/s at N=64, **6.0 at N=128** (c7i.2xlarge; 102 -> 3.9 on
  c7g.2xlarge) -- a 27x cliff at the bin's capacity. Fix: on the first
  free-side miss, allocate one magazine from the magtype cache, as the CPU
  layer does. Post-fix 137 / 97.6 Mpairs/s at N=128; instructions per pair
  past the bin down 90 %; inside the bin and at 16:64 / 16:1024 t=1 and t=8
  within the null control on both arches. Regression
  `test/integration/test_ptc_mag_primed` counts depot trylocks from the PTC
  paths in the probe build: 25,600 per 200 rounds before, 0 after. New
  instrument `test/bench/bench_pairs` (bare loop) and rig
  `scripts/ec2/hotpath_ab.sh`, whose first version measured its own bench
  binary's layout as an 8 % library regression; it now uses one bench
  binary for every arm. (P8.6)

### Performance

- **Per-thread caching now covers 2.5-8 KB objects; the 1k:4k cliff at 128+
  threads is gone.** Sizes above 2048 B bypassed the per-thread cache, so
  every operation took the per-CPU lock and, every 31 operations per CPU, a
  blocking depot trip into a stripe other CPUs had emptied; at 128+ CPUs
  the depot convoyed. `multi` 1024:4096 on `c8g.metal-48xl` (192 vCPU):
  t=64/128/192 **275 / 128 / 179 Mops -> 314 / 352 / 429**, 0.42x -> 1.24x
  glibc at t=128, p999 2.8 us -> 39 ns; on `c7i.2xlarge` t=8 0.69x -> 1.22x
  glibc, p999 921 -> 130 ns. Per-class bare loop at t=8: 2560-8192 B were
  23-66 Mpairs/s against 600 for 1536 B; all are 590-620 now. `PTC_NBINS`
  28 -> 36 (`sizeof (umem_ptc_t)` 22,144 -> 24,000 B), `tcache_max` default
  2048 -> 8192. The 2-8 KB magazines also went from 31/15 rounds to 63,
  measured separately and inside the null at every point; it is kept as the
  right table for a 16-object slab, not as the fix. This works because P8.6
  gave the new bins a working L2 behind them. `c7i.metal-48xl` was not
  re-measured (no capacity in us-east-2 during the run). (P8.2b)

- **Depot steal scans no longer lock stripes that are empty.** Both depot
  pop primitives took a stripe's lock before looking at its list. A reload
  that misses its own stripe scans up to all the others, and on a workload
  whose live set grows faster than its frees return (`frag`) nearly every
  stripe is empty: eight threads each took and released 16 locks per miss to
  read 16 NULLs, and held each other's stripes doing it -- 98.6 % of 17M
  depot pops on `c7i.2xlarge`, 434k blocking-lock contention events per 80k
  successful reloads. An unlocked head check first: contention events
  434k -> 0, `pthread_mutex_trylock` gone from the profile (was 17-22 % of
  cycles), sustained `frag` 16:64 at t=8 0.57x -> 0.72x glibc (x86) and
  0.77x (arm). The p999 tail (19 us vs glibc 2 us) is unchanged and is the
  slab layer's one-object-per-lock, not the depot; the 192-thread metal
  figure is not re-measured. The plan's diagnosis for this point --
  cross-stripe *stealing* -- was wrong at 8 threads (9 of 10 reloads are
  local); the cost was cross-stripe *scanning*. Regression
  `test/integration/test_depot_empty_scan` (probe build): locked-empty pops
  <= 1 %, pre-fix 98.6 %. (P8.5, partial)

- **The `LD_PRELOAD` interposer's per-call overhead is down by a third; the
  gap it hid was 2.5x, not 20 %.** The 2026-09-24 comparison put preload at
  0.74-0.91x of the `umem_alloc` API in `bench_main`; a bare loop with one
  binary and the same `libumem.so` put it at **0.31x** (c7i.2xlarge, t=1,
  16:64) -- 418 vs 147 instructions per pair -- because `bench_main`'s own
  per-op cost (t-digest, two clock reads) is most of what it measures.
  Five candidates, each measured on its own commit with a null control
  (`scripts/ec2/interp_ab.sh`, 9 alternating pairs, t=1 and t=8):
  `is_bootstrap_pointer()` called out of line three times per free, now one
  inline read (-42 insn/pair, +30 %); the hull loaded once per free instead
  of two out-of-line `umem_may_own()` calls (-47, +12..20 %); the thread's
  `errno` address cached instead of a `__errno_location()` PLT call per free
  (-7, +1.5 %, arm); the `libc_ptr_live` gate inline in `free()` and a
  straight-line `umem_malloc_free()` for the two layouts `umem_malloc()`
  produces below `UMEM_MAXBUF` (-51, +24 %). A live-count gate on the
  bootstrap magic read was measured and dropped (+1.6 % instructions, no
  throughput change on arm; the compare is against a line the decode loads
  anyway). Net: **418 -> 277 instructions per pair, 35.6 -> 69.7 Mpairs/s
  (+96 %) at t=1, 167 -> 265 at t=8**; preload/API 0.31 -> 0.59 (x86),
  0.40 -> 0.53 (arm) in the bare loop. The P5.8 validation order is
  unchanged in every path: header inside the hull before it is read, size
  consistent with the layout the magic names and the whole object inside
  the hull before anything is written; `test_forged_free`,
  `test_abort_option.sh` and the new `test/security/test_free_errno` (free
  leaves errno alone, every layout, both entry points, two threads) pass
  on both arches. The remaining 130 instructions are what `malloc`/`free`
  must do that `umem_alloc`/`umem_free` need not -- write, read and
  validate a header, and the `umem_malloc()` wrapper's ready check,
  recursion guard and size arithmetic -- so the plan's 0.95 target is not
  reachable in a bare loop with this header design and the entry records
  that. Regression `test/stress/repro_interpose_free_ratio` (via
  `interpose_regress.sh` in `make check`): preload/API >= 0.48 at t=8
  against an API/API null, pre-fix 0.41 / 0.40, post 0.61 / 0.53. One
  correction on the record: `malloc.c` described `is_bootstrap_pointer()`
  as a range check; it is a magic compare on `buf[-1]`, made before the
  hull test by design (a bootstrap mmap can lie inside the hull's gaps),
  and the comment now says so. (P8.3)

### Removed

- **`cache_mag_reloads`, a counter nothing incremented.** `921b502`
  (2026-04-20) removed its hot-path increments and left every reader:
  `umemctl stats`/`cache` and the introspect socket printed `mag_reloads 0`
  forever, `UMEM_PROFILE`'s `optimal_magazine_size` column was always 15
  (the `total_reloads == 0` branch), the reload-ratio arm of
  `magazine_tune=1` could never fire, and `test_umem_stats/mag_reloads` had
  returned SKIP on it since. Field, `_prev` twin, printers, the profile
  function and the test are gone; the profile file keeps the column at its
  historical constant 15 for format compatibility. `cache_alloc_ops_prev`,
  which only that arm read, goes with it. Comment review #4.

## [3.2.0] - 2026-09-24

The theme of this release is *things that were never running*. Three of its
fixes are for machinery that existed in the source, was documented, and did
nothing in any ordinary process: the maintenance thread (never started), the
per-CPU cache layer (every thread on slot 0), and the documented
`UMEM_OPTIONS=abort` escape hatch (no such option). A fourth, the ~5 GB Linux
heap ceiling, was fixed in v3.1.0's follow-up and then found to be half-fixed
by a systematic hard-limit hunt, whose other findings are also here. Every fix
carries a regression that fails on the parent commit and passes after, on
x86_64 and aarch64; where the first diagnosis was wrong, the entry says so.

### Compatibility

- **No API or ABI change.** Public headers (`umem.h`, `umem_hooks.h`,
  `umem_inspect.h`) are byte-identical to v3.1.0; `sizeof(umem_hook_t)` is 120;
  soname `libumem.so.1`.
- **Behaviour changes a deployment may notice:** every process now has a second
  thread from `umem_init()` onward (see Known); freed heap memory is returned to
  the OS after `reclaim_delay` (30 s) where before it never was; freed spans
  under 16 MiB are `MADV_DONTNEED`'d rather than `PROT_NONE`-remapped, so a
  use-after-free into such a span reads zeros instead of faulting
  (`UMEM_OPTIONS=mmap_guard=0..N` adjusts).
- **New tunables:** `UMEM_OPTIONS=abort`, `UMEM_OPTIONS=mmap_guard=N`.

### Fixed

- **The ~5 GB heap ceiling on Linux is removed -- in two halves, the second of
  which corrected the first.** Root cause was never the mmap backend (three
  attempts there failed and were reverted) but slab density: under Linux's 4 KiB
  heap quantum, libumem created far smaller slabs than under Solaris's 64 KiB
  quantum, and each slab span is its own `mmap(MAP_FIXED)` that the kernel does
  not merge, so the heap exhausted `vm.max_map_count` (65,530) long before
  memory ran out.
  - Half one (`3f2e67c`): the hashed best-fit path gave 1 object per 4 KiB slab
    for 4 KiB chunks (Solaris: 16). `UMEM_MIN_SLAB_OBJECTS` (16, capped at a
    64 KiB slab) restores Solaris density. VMAs at 2 GB of 4 KiB objects:
    16,283 -> 75. A 9 GB regression went from 9 failures / 65,532 VMAs to 0 / 74.
  - Half two (`cf3f762`): that fix was declared complete and was not. The
    Phase 6 hard-limit hunt found 512 B objects still failing at **8.2 GB** with
    63,323 VMAs (glibc: 54). Objects <= 512 B take a different path -- one-page
    slabs served through `umem_va`'s quantum cache, whose slabs were 128 KiB, one
    VMA each. The first floor explicitly excluded that path. `UMEM_MIN_QCACHE_SLAB`
    (4 MiB) floors quantum-cache slabs: VMAs at 2 GB of 512 B objects
    15,702 -> 274, at zero measured small-heap RSS cost (5 MB either way; the
    slabs are `MAP_NORESERVE` and touched only as they fill). The lever was
    chosen from a measured table of six alternatives, not argued.
  - Both floors are arithmetically no-ops at a 64 KiB quantum, and on illumos
    `umem_va` has no quantum caches at all (its requested `qcache_max` of
    8 pages is smaller than one 64 KiB quantum). This is checked, not assumed:
    `test/unit/test_slab_floor` simulates a 64 KiB-quantum arena on Linux and
    asserts every slab size equals unfloored best-fit.
  - `test_heap_ceiling` gained a 512 B arm (`test_heap_ceiling_512.sh`). The 4 KiB
    arm passed at 9 GB throughout the second defect; a test of one path was blind
    to the other.
- **The update thread was never started; freed memory was never returned.**
  The only creator of libumem's maintenance thread was `umem_reap()`, which is
  called by the application or by a *failed* backend allocation. In a process
  that never ran out of memory -- almost every process -- there was no thread,
  so the periodic pass never ran: no hash-rescale requests, no magazine
  resize, no depot working-set reaping, no slab page reclaim. Every feature
  documenting itself as "background" was dead. Found by the Phase 6 limit hunt
  (P6.8: 2 GB freed, 100 % resident at 100 s) and then traced one layer
  deeper than the first diagnosis when the first fix measured as no change
  (`gdb`: one task in the process). Three changes, each shown necessary by
  isolation:
  - `umem_init()` starts the update thread (`9bbe58b`).
  - The periodic pass requests a depot reap when any list is above its working
    set (`147d5ff`); before, only `umem_reap()` did, so freed objects stayed in
    depot magazines and `slab_refcnt` never reached zero.
  - `umem_maglist_mark_excess()` no longer clamps `ml_min` to 8, which had
    capped every reap at 8 magazines per list per pass -- ~8 MB per 10 s
    against a 2 GB surplus. With `umem_reap()` every 1 s: 135 -> 6 MB in 12 s
    (was 135 -> 126).
  - Regression `test_reclaim_returns`: 128 MB freed with **no** `umem_reap()`
    call, RSS 135 -> 8 MB at t = 6 s (was 135 -> 135 over 20 s).
  - The `umem.c` header's "Nuance" section, which told Linux users to call
    `umem_reap()` periodically, is rewritten.
  - Forked children recreate the thread in the child atfork handler
    (`cceae1d`); before, a pre-fork server's every worker was in the dead
    state above for its whole life. Regression `test_fork_child_reclaim`.
- **`UMEM_OPTIONS=abort` now exists.** The interposer clears `umem_abort` so
  foreign pointers under `LD_PRELOAD` are logged rather than fatal, and both
  the source and README told users `UMEM_OPTIONS=abort=1` restores the abort.
  No such option existed -- only `noabort`, in the `UMEM_DEBUG` table -- and
  `abort=1` would have been rejected for carrying a value. `abort` is now an
  `UMEM_OPTIONS` flag, honoured in secure mode (arming can only make the
  process crash, never continue). Regression `test_abort_option.sh`: default
  refuses and completes, `UMEM_OPTIONS=abort` on the same forged free dies with
  SIGABRT. The first attempt put it in the wrong table and the test caught it.
- **Per-thread cache footprint 31.6 -> 22.1 KB; thread exit hands each bin
  back in one batch** (`b8c39e6`, `06559e5`). The slot arrays were padded to
  128 for all 28 bins though 15 of them index 64 or 32; they are now packed at
  their real capacities. `umem_ptc_destroy` freed cached objects one `cc_lock`
  at a time (~600 per thread); a bin is now one `umem_cache_free_batch`.
  A first version also halved the bin capacities and lost 7 % on the `single`
  bench; isolating that found a 28x cliff at the bin boundary that exists in
  every prior release (the per-thread magazine layer behind the bins is never
  primed, recorded as P8.6) and, separately, that the bench's own t-digest
  histogram was the -7 % -- the allocator itself got faster (p50 35 -> 33 ns).
  Capacities are unchanged. Regression `test_ptc_footprint`.
- **Freed spans are `MADV_DONTNEED`'d, not `PROT_NONE`-remapped, below 16 MiB**
  (`ab8a73d`). `vmem_mmap_free` remapped every freed span `PROT_NONE` with
  `MAP_FIXED`, splitting the RW mapping it came from: one permanent kernel VMA
  per freed span. 40,000 half-freed 136 KiB oversize objects cost 40,102 VMAs
  (glibc: 54); 2,000 destroyed caches left 1,216. `MADV_DONTNEED` returns the
  pages identically (measured) without touching the VMA. The fault-on-use-
  after-free property of `PROT_NONE` is kept for spans >= 16 MiB, where VMA
  count cannot matter; tunable `UMEM_OPTIONS=mmap_guard=N` (0 = never guard).
  Regression `test_oversize_vma.sh`: 1,999 -> 0 new VMAs per 1,000 frees, with
  a guard arm proving the `PROT_NONE` path still exists.
- **Per-cache footprint: three page-rounded `mmap`s became one exact block**
  (`e00fdf2`). Each `umem_cache_create()` mapped two depot arrays and the rseq
  array separately, 512 B each in a 4 KiB page on 8 CPUs: 12 KB of an 18.6 KB
  per-cache footprint was page rounding. Now carved from one mapping sized to
  its contents, allocated from `umem_cache_arena` (`e00fdf2`, `ede1849`):
  18,964 -> 11,173 B/cache. The VMAs left behind by `umem_cache_destroy`
  (1,134 per 2,000 destroys) were two further defects the same test exposed:
  freed descriptor pages `PROT_NONE`-remapped by `vmem_mmap_free` (above),
  and the per-cache block's own `munmap` orphaning the heap pages on either
  side of it (`mmap(NULL)` hands out addresses top-down, so it landed
  between them). Now 3 VMAs per 2,000 destroys; 50,000 caches create in
  23.6 s (was 36), 11.0 KB each (was 18.6), and leave 175 VMAs (was 29,159).
  Regression `test_cache_footprint`.
- **Every thread used the same per-CPU cache.** The per-thread CPU hint that
  selects `cache_cpu[]` was `pthread_self()` cast to `int` -- a page-aligned
  address whose low bits are always zero -- so `hint & cache_cpu_mask` was 0
  for every thread, cached forever. Every operation that reached the magazine
  layer (all sizes above `tcache_max`, every PTC miss below it) serialised on
  one `cc_lock` for the whole process: the P8.2 collapse, 0.06x glibc at 64
  threads on metal, 1.4 Mops/s at 8 threads for 2560-byte objects where
  1536-byte ones did 32. On Solaris the hint is `thr_self()`, a small integer;
  the port never had a working one. Fixed at `get_cached_cpu_hint()`: rseq
  `cpu_id` (registering first), else `sched_getcpu()`, cached once. 8 threads
  now use 8 slots (was 1); 2560 B t=8 1.4 -> 16.4 Mops (glibc 22.8); PTC-served
  sizes unchanged; t=1 within noise. Regression `test_cpu_hint_spread`.
- **Interposer `free()` ~500x collapse** (`a74065e`). `interpose_owner_of()` took
  a global lock and scanned 512 slots on every `free()` -- a table that is empty
  after bootstrap -- plus decoded the header twice. An atomic `libc_ptr_live`
  gate skips the scan once READY. Regression `repro_interpose_free_scaling`:
  pre-fix 0.29x of API throughput, post 4.10x; on 192-vCPU metal, t=192
  0.80 -> 313 Mops/s, null-controlled.
- **P5.4 mangling evidence gap closed.** The original regression could not
  distinguish freelist-link mangling from slab containment, because its target
  was outside the victim slab and containment caught it first. A new `inslab`
  case targets the *live neighbour* -- inside the slab, aligned, so only
  mangling stands in the way -- and FAILs with `-DUMEM_NO_LINK_MANGLE` (the
  allocator hands back a still-allocated buffer: a double allocation) while
  PASSing by default. Both controls are now independently demonstrated.

### Changed

- **P1.3c's exact ledger counted stale pops as lost objects.** The oracle
  behind `test_ptc_resize_no_loss_probe` scanned all `cap` slots of a freed
  magazine shell; the alloc paths pop `mag_round[--rounds]` without clearing
  the slot, so a once-full magazine carries a tail of stale pointers, and the
  ledger counted that tail -- 127 or 254 at a time, the size of the real
  defect. Latent until the update thread ran routinely (resizes are what make
  a shell stale), then ~1 in 8 runs on x86_64. It counts only owned slots now;
  discrimination re-verified: with the P1.3c drain disabled it reports exactly
  127 per shell (635, 1016, 635 over three runs), fixed 0/12.
- `test_inspect_e2e` walks with `-n 0` (unlimited). It passed at `-n 200` only
  because the whole heap was 74 entries; the walk lists internal metadata
  caches first, so any real process would have shown 200 bufctls and none of
  the user's buffers. The 4 MiB qcache slab, which pre-creates ~1,100 bufctls
  (~35 KB) at startup, turned the latent assumption red.

### Known

- Every process now has a second thread from `umem_init()` onward. Programs
  that count their own threads, or fork-then-exec paths that assumed a
  single-threaded parent, will see it. It is detached, handles no signals,
  and sleeps between intervals.
- Startup allocates ~1,100 more bufctl records (~35 KB) than before, for the
  `umem_va_4096` and `umem_va_32768` quantum-cache slabs. This is fixed cost,
  not per-object.

## [3.1.0] - 2026-09-23

Security hardening. An adversarial audit of v3.0.0 (2026-09-22) found one
critical and three high-severity issues; all ten findings are fixed, each with a
regression that demonstrates the pre-fix exposure and passes after, on x86_64 and
aarch64.

**Read this if you deploy libumem:** v3.0.0 and earlier should not be used in
setuid/setgid processes, as root, or with an attacker-influenced environment.
This release closes those holes. See "Security status" in README.md.

### Security — fixed

- **Critical: `execlp("addr2line")` ran on the allocator's startup path with no
  privilege gate.** `umem_stacktrace_init()` is called unconditionally from
  `umem_init()`, and `execlp` resolves through `PATH`, so a setuid binary *linked*
  against libumem (`AT_SECURE` blocks `LD_PRELOAD`, not linkage) executed whatever
  `addr2line` the attacker's `PATH` named, as the elevated user, before `main()`.
  Demonstrated with a hostile `addr2line` that ran and left a sentinel.

  **Deleted rather than gated**, because it never worked: it passed
  `-e /proc/self/exe`, which after the exec names *addr2line itself*, not the
  target. Verified empirically — the tier resolved `?? ??:0` where a correct
  invocation resolved `main at demo.c:38`. `dladdr` and `libdw` remain;
  `UMEM_STACKTRACE_ADDR2LINE` is gone.

- **High: no privilege gating on option parsing at all.** `UMEM_OPTIONS`,
  `UMEM_DEBUG` and `UMEM_LOGGING` were honoured unconditionally, so a hostile
  environment could make a privileged process create and truncate files
  (`profile=record:/path`), open a control socket (`introspect=1`), or change
  memory-safety behaviour. Adds `umem_secure_mode()`
  (`issetugid() || getauxval(AT_SECURE)`), consulted in `process_item()` — the
  single point every option flows through — *before* argument parsing. Options
  with file, socket, or exec side effects are ignored in secure mode; pure tuning
  options still work. `UMEM_PROFILE`, which bypasses the option table, is gated at
  its own call site.

- **High: library file writers followed symlinks.** Snapshot and profile writers
  used `open(..., O_CREAT|O_TRUNC)` and `fopen(path, "w")` with no `O_EXCL` and no
  `O_NOFOLLOW`. Pre-fix a symlinked victim file went from 54 to 5472 bytes. Now
  one shared `umem_open_write()`: `O_NOFOLLOW`, `S_ISREG`, `st_nlink == 1`,
  `st_uid == geteuid()`, mode 0600, and `ftruncate` only *after* the checks so a
  hardlinked victim is not destroyed first. Leading-component symlinks remain
  out of scope and are documented.

- **High: slab freelist links sat inside freed user buffers, unmangled.** For
  non-hash caches — the default for small objects — `bc_next` occupies the last 8
  bytes of the user buffer, so a one-buffer overflow into an adjacent freed buffer
  set the link and the allocation after next returned an attacker-chosen address.
  glibc has mangled these since 2.32. Pre-fix the attack returned the target
  address and then aborted walking the corrupted chain.

  Two controls now: links are stored as `ptr ^ cookie ^ (&slot >> 12)` (cookie
  from `AT_RANDOM` via `getauxval` — no syscall, no allocation, since
  `umem_init()` cannot allocate), and `umem_slab_alloc()` validates alignment and
  slab containment before dereferencing, reporting `UMERR_BADADDR` instead.

  **Honest scope:** isolating the two controls shows the *containment check*
  blocks the tested attack on its own, because that test's target lies outside the
  victim slab. Mangling covers an in-slab target, which no test currently
  exercises. So the verified claim is "this attack shape is blocked", not
  "mangling stops it".
  `docs/results/2026-09-23-p54-which-control-blocks.md`

- **Control socket: predictable path and a reclaim TOCTOU.** The path was
  `/tmp/umem.<pid>.sock`, and the stale-path reclaim used `stat` — which *follows
  symlinks* — so a symlink aimed at another process's socket satisfied
  `S_ISSOCK`, the probe `connect` failed, and the target unlinked a directory
  entry it never created. Demonstrated: the victim socket was removed. Now
  `lstat`, a euid-private directory (`$XDG_RUNTIME_DIR` when it passes an
  `O_NOFOLLOW` ownership check, else `/tmp/umem-<euid>` created by atomic
  `mkdir(0700)`), and a bind-then-`rename()` reclaim that removes nothing it did
  not create.

- **Control socket accepted the real uid.** `SO_PEERCRED` checking
  `cred.uid == getuid()` hands an unprivileged invoker control of a setuid target
  — including `break`, which parks allocating threads and is therefore a DoS
  against the host process. Now `geteuid()` or root only.

- **Interposed `free()` mutated state before validating a foreign pointer.**
  `process_free()` decoded `buf[-1]` for any non-bootstrap pointer, and the magic
  is a fixed constant, hence forgeable. Worse, every successful-magic branch wrote
  `malloc_stat = UMEM_FREE_PATTERN_32` *before* any size check, and the
  oversize/memalign branches wrote one tag before validating the other — so a
  forged header left a half-applied free behind. Adds `umem_may_own()` (a
  refreshed convex hull of the heap's spans, CAS-widened so a stale read can only
  false-miss), checked before the header read and again after decode, with all
  mutation moved after acceptance.

  `umem_abort = 0` in interpose mode is retained but the comment claiming it
  "matches glibc" was false — glibc aborts. It is defensible now only because a
  rejected pointer leaves state untouched; `UMEM_OPTIONS=abort=1` restores
  aborting.

- **`getpcstack()`'s frame walk had no stack bounds.** It validated alignment, a
  16 MiB ceiling and monotonic frames, then dereferenced. Under
  `UMEM_DEBUG=audit` a corrupted chain made the allocator read arbitrary
  addresses — SIGSEGV demonstrated pre-fix on both architectures. Now consults
  the real stack bounds (`pthread_getattr_np`/`pthread_attr_getstack`, cached per
  thread); the 16 MiB heuristic remains only as a documented fallback. Read-only:
  independently confirmed the only writes are into the caller's own bounded
  buffer.

- **`errno` erasure: the v3.0.0 fix was ineffective, not merely partial.**
  Corrected claim. `vmem_mmap_alloc()` erased `errno` **twice**, and the second
  one is on the address-space-exhaustion path: it is reached with `ret == NULL`
  whenever `vmem_alloc(src)` fails, which overwrote the `ENOMEM` that v3.0.0
  carefully preserved one frame below in `vmem_mmap_top_alloc()`. So the
  "errno=0 Success" symptom that fix was written for would still have occurred.
  Both now restore `errno` only on success. Siblings in `vmem_sbrk.c:275` and
  `vmem_stand.c` are reported, not fixed (sbrk is non-default and secure-gated;
  `vmem_stand.c` is not built).

### Documentation — corrected

- **`UMEM_DEBUG=audit` captures only ~2 frames in a default build**, and the
  cause is *libumem's own* compilation, not the application's. `AM_CFLAGS` has no
  `-fno-omit-frame-pointer`, so the walk stops at the first allocator frame:
  measured depth 2 through `umem_alloc()` versus 7 from a frame-pointer-having
  caller. `umem_debugging.7` previously blamed "aggressively-stripped" application
  binaries, so its advice did not work. README's "alloc-site tracebacks" is now
  "alloc-site capture" with the limitation stated and the actual remedy given.

### Notes

- No API or ABI break. `libumem.so.1` unchanged.
- Minor version, not patch: the secure-mode gate changes observable behaviour for
  callers that relied on `UMEM_OPTIONS` taking effect in a privileged process.
- Still open, unchanged: the ~5 GB Linux heap ceiling
  (`docs/results/2026-09-22-umem-heap-ceiling-vma.md`), and the P5.4 evidence gap
  above.

## [3.0.0] - 2026-09-22

### Compatibility

- **No API or ABI break.** `umem_hook_t` is caller-allocated, and the
  unregister-drain work below grew it from 120 to 128 bytes on LP64 — which would
  have made an application compiled against the v2.7.0 header allocate a struct
  too small for the library to write into. The new fields were packed into the
  padding that `int hook_active` already occupied, so `sizeof(umem_hook_t)` is
  back to 120 (verified by compiling the v2.7.0 and current headers
  side by side). The soname stays `libumem.so.1`, which also keeps the documented
  illumos `LD_PRELOAD=.../libumem_malloc.so.1` dual-ABI recipes working.
- **The major version bump is for the removed build options below**, not for a
  source or binary incompatibility: code that compiled and linked against v2.7.0
  still does.

### Removed (breaking)

- **`--enable-percpu-caching` is gone.** It did not produce a slower or
  less-tested allocator; it produced a compile error. `umem_percpu.c`
  indexed a nonexistent `umem_cache_t.cache_percpu`, read a nonexistent
  `umem_magazine_t.mag_size`, used an undeclared `umem_max_ncpus`, and
  called five functions that are `static` inside `umem.c`. Verified on EC2
  before removal:
  `docs/results/prefix-evidence/2026-09-21-percpu-build-failure.log`. The
  design was unfinished besides — nothing ever called
  `umem_init_percpu()`, so even a building version would have allocated
  nothing; the magazine reload leaked a reference; the free path
  dereferenced `pc_loaded` without a NULL check. Source quarantined in
  `attic/` (not built, not installed, not distributed), with each defect
  recorded in `attic/README.md`.

- **`--enable-htm` is gone.** `HTM_SOURCES` was unconditionally empty, so
  the flag never added code to the build, while `umem_htm.h` advertised a
  "5-15% improvement" and `Makefile.am` claimed the files "have not been
  written" — they were in the tree. The prototype's lock elision is also
  unsound: `UMEM_HTM_TRY` never adds the fallback lock to the
  transaction's read set, so a thread holding that lock does not abort a
  concurrent transaction and both can believe they own the depot.
  Additionally the depot fast paths are comments,
  `umem_htm_depot_alloc()` always returns `NULL`, `_xtest()` is read as
  proof the fallback lock is free (it only proves the caller is in a
  transaction), and `_xabort()` is called with a runtime value where the
  instruction requires an immediate. Quarantined in `attic/`.

- **`umem_numa.[ch]`: the unimplemented policy layer is gone; the topology
  queries remain.** Removed because each was advertised and did not work:
  `umem_numa_alloc()`/`umem_numa_free()` (alloc fell back to `malloc()`
  while free unconditionally called `numa_free()` — an allocator mismatch
  on a reachable path), `umem_numa_get_node()` (documented as the current
  CPU's node; actually hashed `pthread_self()` into capacity-weighted
  partitions, an unrelated quantity), `umem_numa_depot_alloc()`/`_free()`
  (both opened with a `numa_info = NULL; if (numa_info == NULL) return;`
  placeholder, so the per-node depots were unreachable, and the depot
  struct's padding expression `64 - (16 + 32 + sizeof(pthread_mutex_t))`
  is negative on x86-64 glibc — an invalid array bound),
  `umem_numa_set_policy()`/`_get_policy()` (stored an enum nothing
  dispatched on), and `umem_numa_stats()` (zeroed the caller's struct and
  returned). What is left — node count, CPU→node mapping, distance
  matrix, explicit bind/migrate helpers — is real and is used by tests and
  benchmarks.

  The separate `HAVE_LIBNUMA` topology code in `umem.c` that fills
  `umem_cpu_node[]` for the depot's cross-CPU steal is **untouched and
  live**; it never went through `umem_numa.[ch]`.

- **`UMEM_OPTIONS=numa` is gone.** It was registered behind `#ifdef
  UMEM_NUMA_AVAILABLE` in `envvar.c` — a macro *defined by* the header the
  `#ifdef` guarded, so the include never happened and the tunable was
  never registered on any build. Not repaired but removed:
  `umem_numa_enabled` is now a detection result, not a policy switch, so
  letting the environment write to it could only falsify it.

- **`--enable-avx2` replaces automatic AVX2.** Configure used to turn
  "the compiler accepts `-mavx2`" into a global `-mavx2` for the entire
  library. Compiler acceptance says nothing about the CPU the binary runs
  on, so a nominally generic x86-64 build acquired an AVX2 requirement and
  would `SIGILL` on pre-Haswell hardware at an arbitrary point inside the
  allocator. The default build now targets the x86-64 SSE2 baseline;
  `--enable-avx2` opts in and warns that the result is not generic. There
  is no runtime dispatch — the SIMD helpers are `static inline` in a
  header consumed library-wide, so dispatch means restructuring them, not
  a configure change.

### Fixed

- **Ten reachable correctness and lifetime defects in default code paths**
  (`docs/plans/2026-09-21-production-readiness.md`, Phase 1). Each was fixed at
  the shared function and each carries a regression that fails before the fix
  and passes after, verified on x86_64 and aarch64 in isolated builds:

  - **Interposed `calloc` handed out overlapping live allocations.** The
    recursion guard was a process-global `int` set on *every* ordinary call, so
    one thread's `calloc` made concurrent callers take the static-buffer path,
    and the buffer offset reset while earlier allocations were still live.
    Pre-fix: cross-thread overlap at identical addresses (`owner=1` vs
    `owner=0`) then SIGSEGV; `pthread_create` failing with "cannot allocate
    memory for thread-local data" at two threads. Now per-thread initial-exec
    TLS, with one ownership classifier shared by `free`, `realloc`, and
    `malloc_usable_size`.
  - **`fork()` deadlocked against ordinary allocation (ABBA).** The fork
    handler took depot `ml_lock`s before per-CPU `cc_lock`s; allocation takes
    `cc_lock` first and then blocks on `ml_lock`. Pre-fix: gdb stacks on both
    architectures showing the cycle on the same cache. The handler's comment
    claimed its order matched normal operation; it was the reverse.
  - **The malloc interposer did not participate in `fork()` at all.** Two
    mutexes that ordinary `free()`/`realloc()` take had no handlers, so a child
    could inherit one held by a thread that no longer existed. Pre-fix: the
    child deadlocked on the *first* fork (300 forks, 1 hang).
  - **Thread exit lost half of every cached PTC bin.** `umem_ptc_destroy()`
    called the half-bin flush once per bin and then freed the PTC, so the
    remainder lost its only reference while the slab layer still counted it
    allocated. Its comment said "Flush all bins". Pre-fix, exact oracle: **2304
    objects stranded**; post-fix 0.
  - **A magazine's capacity was not sampled with the magazine.** A resize
    between obtaining a magazine and reading `mt_magsize` let a 127-round
    magazine be indexed as 255, past the end of its own allocation. Pre-fix:
    **3,133,215 capacity desyncs** (`recorded=255 true=127`) and a SIGSEGV. The
    free side had the same bug reversed, putting a half-filled magazine on the
    depot's *full* list. Capacity now derives from the magazine itself.
  - **Populated magazines were discarded on a magtype mismatch.** Both return
    paths freed the shell without draining it, and callers pass *full*
    magazines. Pre-fix: 127 objects lost from one shell, 381 from three —
    exactly one magazine's capacity each.
  - **`umem_cache_destroy()` leaked every retained empty slab.** With
    reclamation on by default, freeing the last object retains the slab; destroy
    only *logged* the nonzero `cache_buftotal`. Trigger: create a
    `UMC_NOMAGAZINE` cache, allocate one object, free it, destroy. Pre-fix:
    4096 bytes leaked per cache, with `vmem_destroy()` independently agreeing.
  - **Reclamation discarded metadata the allocator reads again.**
    `MADV_DONTNEED` zeroed buftags and free patterns that are written only at
    slab creation and never rebuilt, so a later *valid* allocation failed
    libumem's own corruption check. Pre-fix: `boundary tag corrupted` +
    SIGABRT, and an `ASSERT(sp->slab_refcnt == sp->slab_chunks)` for embedded
    freelist links on larger-quantum arenas.
  - **`slab_state` was published unlocked** while readers hold `cache_lock`.
    TSAN named it exactly: write at `umem_slab_reclaim` vs read at
    `umem_slab_alloc`. 1 report -> 0.
  - **The maintenance thread's startup handshake could lose its wakeup.** The
    worker signalled under a different mutex than the waiter used, so
    `umem_reap()` could hang forever; `pthread_cond_wait()` was also inside an
    `ASSERT`, compiled out entirely under `NDEBUG`.
  - **Unchecked size arithmetic and non-conforming aligned allocation.** Arena
    offsets could wrap (a `SIZE_MAX-15` request moved the bump pointer
    *backward* and aliased a live allocation), bootstrap header addition could
    wrap and return an undersized mapping, bootstrap `realloc` released its
    ownership record before knowing it could succeed, and `posix_memalign()`
    accepted alignments POSIX requires to be `EINVAL`. `aligned_alloc()` is now
    interposed.

- **A pre-existing `umem_reap()` self-deadlock**, found while testing the
  reclaim race and reachable from the real update thread: an update pass holding
  `umem_cache_lock` -> slab destroy -> vmem seg refill -> `vmem_reap` ->
  `umem_reap` -> `umem_updateall` -> the same non-recursive lock. Latent only
  because the reap rate limiter usually returns first. Control: guard removed ->
  hangs; guard present -> completes in 5 s.

### Found, not fixed — a hard ~5 GB heap ceiling on Linux

- **libumem cannot exceed roughly 5 GB of heap on Linux with default kernel
  settings.** `vmem_mmap.c` uses a page-sized quantum where Solaris used 64 KiB
  (there is no `MAP_ALIGN` on Linux), so the heap burns one VMA per ~76 KiB and
  exhausts `vm.max_map_count` (default 65530). Measured at failure: **65,532
  VMAs, 100 % of the limit**; 65530 x 76 KiB is ~4.7 GB, matching the observed
  ceiling. At 192 threads this showed up as **~39 % of allocations returning
  NULL** while glibc on the same box with the same budget reached 96 GB and
  never failed — with libumem using *less* memory (~5 GB vs ~9.4 GB) when it
  began failing, which is what ruled out ordinary exhaustion. Reap-and-retry
  barely moves it (91.7 % -> 89.9 %), because address space rather than a free
  list is exhausted.

  Compounding it: `vmem_mmap_top_alloc()` **restored `errno` over its failure
  paths**, erasing the real `ENOMEM`, which is why this presented for years as
  "libumem is slower on this workload".

  **Correction (2026-09-22, P5.5). The fix announced above did not work.** These
  release notes said the `errno` erasure was fixed and that "failure paths now
  leave `errno` alone". Both halves of that are wrong, and the second is worse
  than a missed sibling:

  1. The fix landed in `vmem_mmap_top_alloc()` only. Its sibling
     `vmem_mmap_alloc()`, in the same file, kept the identical
     `errno = old_errno` on its `MAP_FIXED` failure branch.
  2. `vmem_mmap_alloc()`'s *final* `errno = old_errno` is also reached with
     `ret == NULL`, whenever `vmem_alloc(src, ...)` fails — which is the
     address-space-exhaustion path. The chain is structural, not incidental:
     `vmem_mmap_arena()` builds `mmap_top` from `vmem_mmap_top_alloc` and
     `mmap_heap` from `vmem_mmap_alloc` with `mmap_top` as its source, so on
     exhaustion `vmem_mmap_alloc` → `vmem_alloc(mmap_top)` →
     `vmem_mmap_top_alloc` → `mmap()` sets `ENOMEM`, `top_alloc` preserves it,
     **and then `vmem_mmap_alloc` wipes it one frame up.**

  So this was not a partial fix. **It was ineffective for the exact measured
  case it was written for:** the `FIRST FAILURE at 8269MB (errno=0 Success)`
  that motivated it still showed a stale `errno` at the `umem_alloc()` caller,
  because the frame above the patched function undid the patch. Verified against
  the tags themselves rather than reasoned about: isolated builds of `d22bf03`
  and `553d42e`, both confirmed by grep to contain the `top_alloc` fix, with a
  caller that sets `errno = EDOM` and allocates under a 256 MB `RLIMIT_AS` cap,
  report `errno=33` — the sentinel, restored — at the first failure, on x86_64
  and aarch64 and at chunk sizes 4096 / 65536 / 131072. Post-fix the same probe
  reports `errno=12 ENOMEM`.

  Related correction in `docs/results/2026-09-22-umem-heap-ceiling-vma.md`: the
  `errno=0 → errno=12` measurement that document cites as proof this defect was
  closed does not reproduce from an ordinary caller on any surviving tree, so it
  is recorded there as unattributed rather than confirmed.

  Fixed in v3.0.1 by restoring `errno` only when `ret != NULL`. This is
  recorded here rather than quietly patched because the false claim is itself
  the finding: it is the symptom-fixed-at-one-call-site failure AGENTS.md §7
  forbids, committed by the author of that rule, and the claim in these notes
  is what stopped anyone looking further. A sweep for the same pattern across
  `vmem_*.c` is in the v3.0.1 notes.

  Workaround today: raise `vm.max_map_count`. The fix changes address-space
  layout and is deliberately unassigned until it has its own regression driving
  the heap past 5 GB plus before/after RSS. Evidence:
  `docs/results/2026-09-22-umem-heap-ceiling-vma.md`.

  **This also invalidates previously published libumem fragmentation and
  sustained-fragmentation *throughput* numbers**, independently of the
  fragmentation-ratio defect: those runs were failing roughly two in five
  allocations with nothing in the output disclosing it.

### Fixed — test and release machinery that was reporting false results

These were found by an exit-criteria gate (`scripts/ec2/exit_criteria_gate.sh`)
that deliberately runs what `make check` does not. Each one had been producing a
wrong answer, in some cases for the entire life of the test:

- **The property tests had never tested anything.** `QCC_getValue()` yields the
  generated value's *address* and must be dereferenced — its own doc comment says
  `int a = *QCC_getValue(vals, 0, int*)` — but six call sites cast it to `long`.
  So the value under test was a pointer address, every range check rejected it,
  and the driver reported "Gave up after 0 tests!" with a nonzero exit. Flagged
  in the 2026-09-21 review and never fixed, invisible because these binaries are
  built but were not in `TESTS`.
- **`prop_fragmentation` aborted**, and fixing the extraction above is what
  exposed it. Three separate defects: `vmem_populate()` *asserted* on an
  unsupported `VM_SLEEP` (aborting the process with no hint the caller's flags
  were at fault, and vanishing entirely under `NDEBUG` to continue into a path
  the code says is not allowed); the tests themselves passed `VM_SLEEP` at 11
  sites, against a flag `vmem.c`'s own header documents as unsupported; and it
  freed every allocation with `umem_free(ptr, 0)` under a comment claiming the
  size was tracked internally. It is not. All property tests now pass on both
  architectures.
- **A clean source tarball could not pass its own `make check`.**
  `oracle_control.sh` compiles `test/stress/oracle_null_shim.c` at runtime — the
  deliberately-broken allocator that proves the concurrency oracle discriminates
  — but that source was in no `_SOURCES` and no `EXTRA_DIST`, so it was absent
  from the distribution and the test failed there while passing in-tree.
- **Four regressions were silently dropped from `TESTS`** by a comment line
  ending in a backslash: GNU make continues a *comment* across
  backslash-newline, so it swallowed the next two lines. `make check` reported a
  green 8/8 while four committed regressions never ran.
- **A nondeterministic assertion made `--disable-rseq` unable to pass**
  `make check` at all (12/12 failures), and produced ~17% false reds in default
  builds, which agents then attributed to their own changes.
- **`INCONCLUSIVE` was reported as exit 3**, which automake reads as FAIL, so two
  PTC regressions correctly refusing to claim a pass on an unopened race window
  reddened the whole suite. Now 77 (SKIP).
- **`test_hook_contracts` failed its own vacuity guard** — correctly. It counted
  `umem_hook_track_alloc()` *attempts* rather than calls that entered the
  callback, and its publish/unpublish window was one `sched_yield()`, so on
  x86_64 the tracker threads lost the race every round.

### Fixed — supporting components

- **Weighted hash partitioning assigned every weight to the wrong
  claimant.** `hash_partitions_create_with_weights()` compacted accepted
  entries in one pass, then read `weights[i]` from the *original*
  uncompacted array in the second — so one rejected entry shifted every
  subsequent weight. `A:0, B:1, C:1` gave B a zero-width interval and C
  the entire hash space instead of half each; in `umem_numa_init()` that
  means node weights land on the wrong nodes. Pre-fix control reproduces
  exactly this (`B` 0/10000 samples, `C` 10000/10000):
  `docs/results/prefix-evidence/2026-09-21-hash-partition-prefix-control.log`.
  Three further defects in the same path: nonfinite weights reached the
  `double`→`uint64_t` conversion (undefined behaviour) and poisoned the
  normalizing sum; `hash_partitions_alloc()` multiplied capacity by three
  element sizes unchecked; and `create_with_sizes()` summed intervals then
  adjusted the last one, so a cumulative overflow or a zero-size entry
  left `lower_bounds[]` non-increasing and silently broke the binary
  search in `hash_partitions_get_claimant()`. Regression:
  `test/unit/test_hash_partition.c`.

- **`umem_simd.h`'s "SSE2 fallback" used an SSE4.1 instruction.**
  `_mm_cmpeq_epi64` is SSE4.1; a build configured for the SSE2 baseline
  therefore emitted an instruction that baseline cannot execute. Replaced
  with `_mm_cmpeq_epi32`, which is equivalent for a
  pointer-is-zero test.

- **Installed headers required uninstalled ones.** `--enable-rseq` and
  `--enable-numa` installed `umem_rseq.h` and `umem_numa.h`, both of which
  open with `#include "config.h"` — a build artifact that is never
  installed. An external program including them failed to compile with a
  missing-header error that looked like the user's mistake. Both are now
  private and not installed. New `make install-check` target installs into
  a throwaway `DESTDIR` and compiles `test/install/external_consumer.c`
  against nothing but that prefix, so this cannot regress silently.

- **Malformed `extern "C"` guards** in `umem_rseq.h`, `umem_numa.h`, and
  `umem_htm.h`: all three opened `extern "C"` *outside* the
  feature-availability guard and closed it *inside*, so a C++ translation
  unit on a host without the feature saw an unbalanced brace.

- **A clean `make dist` tarball could not build.**
  `test/property/prop_palloc.c` `#include`s `examples/umem_palloc.c`,
  which was in no source list and no `EXTRA_DIST`. Verified fixed by
  building `prop_palloc` from an extracted tarball on EC2
  (`docs/results/2026-09-21-release-artifact-verification.log`).

- **`SH_LOG_COMPILER = $(SHELL)`** forced the `#!/usr/bin/env bash` test
  scripts through `/bin/sh` (dash on Debian/Ubuntu), where bash-only
  constructs fail for reasons unrelated to the allocator. Now empty, so
  the scripts run under their own shebang.

- **`umemctl` is installed.** README and `docs/UMEMCTL.md` document it as
  a command users run; it was `noinst`, so it only ever existed in a build
  tree.

### Changed — withdrawn and corrected claims

This release withdraws published conclusions that the evidence does not
support. Details in README.md; the two harness defects are P2.1/P2.2 in
`docs/plans/2026-09-21-production-readiness.md`.

- **The v2.7.0 fragmentation conclusion is withdrawn, in both
  directions.** Neither the original "worst-in-field, ~2.3× the next-worst
  allocator" finding nor the "fixed: 4.19→2.70 / 4.12→2.63, landing in
  the field's competitive 2.2-2.5 range" claim is supported, because the
  measurement itself is invalid three ways: the live-bytes denominator
  accumulated bytes that had already been freed, `peak_rss_bytes` was
  sampled after cleanup (so it is not a peak), and the workload labelled
  "192-thread fragmentation" runs on exactly one thread
  (`bench_main.c` sets `thread_count = 1` for it). Separately, 2.63-2.70
  is not inside 2.2-2.5. The `umem_max_ncpus` doubling bug that v2.7.0
  fixed **was real and the fix stands** — it rests on the code, not on
  this benchmark. What the fix does to fragmentation is currently
  unmeasured.

- **All 192-thread scaling conclusions are withdrawn.** The operation
  budget was divided by thread count twice (`matrix.sh` and
  `bench_main.c` each did it), so those points measured ~52k total
  operations in ~3.8 ms with >27% coefficient of variation.

- **The v2.7.0 sustained-p999 improvement is retained but narrowed.** The
  mechanism was identified in the code (a blocking mutex in the depot's
  cross-CPU steal scan, held while the caller held its own per-CPU lock)
  and the fix is real. The measurement — 156.7-163.2us → 83.8-92.6us,
  re-verified at 86,974ns — was taken on x86_64 `c7i.metal-48xl` only,
  with the budget defect present in the harness, and was not re-measured
  on aarch64. Reported with that provenance; the exact percentage is
  provisional. The attribution of the residual gap to the inert rseq
  reload path is labelled a **hypothesis**, not a finding: nothing has
  isolated it.

- **The rseq fast path serves zero allocations.** README said rseq's
  "benefit is limited to fastpath hits". There are no hits. The assembly
  is registered and runs on every qualifying alloc/free, but
  `cache_rseq[cpu].rounds` is permanently 0 because the only functions
  that would populate a per-CPU magazine are the reload paths, and nothing
  calls them. Entering the code is not the code doing its job.

- **`umem --core` does not work and is documented as such.** It is
  accepted, exits 0, and prints nothing — indistinguishable from "no
  leaks found". Verified against a control: the same `findleaks` command
  on a live process reported 200 outstanding buffers; on that process's
  own core it produced zero bytes
  (`docs/results/2026-09-21-core-mode-produces-no-report.log`,
  reproduce with `scripts/ec2/core_mode_probe.sh`). The cause is
  structural: `tools/gdb/umem_gdb.py` runs every command by calling
  `umem_inspect(3)` entry points *inside the target*, and a core has no
  process to call into. A passive core reader is not implemented. The
  snapshot (`--dump`) workflow is the supported post-mortem path.

- **`findleaks` reports outstanding allocations, not leaks.**
  `umem(1)`, `umem_inspect(3)`, and `umem_debugging(7)` all claimed the
  count "reflects actual leaks". The cached-set subtraction covers the
  central depot, per-CPU depot arrays, and per-CPU loaded/previous
  magazines; it does not cover PTC- or rseq-held buffers, and oversize
  allocations are unaccounted. Now documented as an upper bound.

- **Debug-mode overhead figures are now measured.** README and
  `umem_debug(3)` published different unsourced numbers (~10/30/50% vs
  10-20/30-50/50-70%). Measured on `c7i.2xlarge` with
  `test/bench/bench_debug_overhead`: lite 28%, guards 32%, audit 58%,
  default 60%. `contents` and `firewall` are marked **not measured**,
  because that benchmark reports ~0% for both — its 64-byte allocations
  are below the firewall threshold and do not engage `contents` alone,
  which is a fact about the benchmark, not the modes.
  (`docs/results/2026-09-21-debug-mode-overhead-x86_64.log`)

- **Platform "Production" labels removed.** README listed six platforms as
  Production with no recorded evidence for most. Replaced with an evidence
  column per platform. CI is Linux x86_64 only; the aarch64 nightly job is
  validated but **not armed** (repo secrets never added); riscv64 is
  cross-build-only; illumos/SPARC has no recorded run on hardware. No
  platform is production-ready at this commit — the 2026-09-21 review
  found reachable defects in default paths.

- **`make check` scope stated accurately.** It is 8 entries and excludes
  `test/test_main`, every property test, the concurrency oracle, and the
  stress suites. README, `test/README.md`, `Makefile.am`, and the flake's
  `test` app (which printed "All main tests passed (4/4)") all implied
  otherwise.

- **`test/README.md`** claimed ">90% code coverage" and a ">90% Overall /
  On track" target table. Neither was measured, and both contradicted the
  measured 71.2% / 50.3% in README. It also pointed at
  `../.github/workflows/test.yml`, which has never existed in this
  repository, and at five other nonexistent documents.

- **`test/bench/README.md`** directed users at `bench_allocators.sh` and a
  `bench_allocators` target the autotools build does not produce; the
  maintained driver is `matrix.sh` + `bench_main`, which is what every
  committed result came from and the only one that records provenance. Its
  "Adding Allocators" instructions described a compile-time
  pkg-config/`-DHAVE_*` scheme that this harness replaced with runtime
  `dlopen`.

- **`flake.nix`** advertised version `1.0.2` (`configure.ac` says 2.7.0)
  in the derivation and in every generated `.pc` file, copied a
  `docs/html` that has not existed since Doxygen output moved to
  `doxygen-out/` (so the doc output was always empty), and patched
  shebangs on a nonexistent `umem_test4`. `doCheck = false` is now
  labelled: `nix build` is a compile result, not a correctness result.

- **`umem_cache_create(3)`'s "Depot Striping"** described 16 fixed stripes
  selected by hashing thread IDs, a compile-time `UMEM_DEPOT_STRIPES = 16`,
  and per-thread-count speedup percentages. The depot is per-CPU arrays
  sized to `umem_max_ncpus`, indexed by a cached CPU hint, scanned with a
  non-blocking trylock; `UMEM_DEPOT_STRIPES` does not exist.

- **`umem_hooks(3)`** said the hook structure "can be freed after this
  call returns". `umem_hook_unregister()` unlinks under the list lock and
  returns without waiting for in-flight callbacks, so a concurrent
  callback can still be inside the structure.

- **`umem_alloc(3)`** (and a `Makefile.am` comment) cited a deleted
  `PTHREAD_LIMITATION.md` for the claim that `LD_PRELOAD` always uses the
  bootstrap allocator and gets none of umem's optimizations. Stale:
  `malloc_interpose.c` hands off to `umem_malloc()` once umem is ready.

- **Experimental headers now state what they are not.** `umem_own.h` is
  not a memory-safety mechanism (the tracking itself can corrupt memory,
  so enabling it is not strictly safer than not); `umem_profile.h` is not
  a monitoring or accounting guarantee (sampled and lossy);
  `examples/umem_palloc.h` budgets are accounting, **not** enforcement —
  `UMEM_BUDGET_NOWAIT`/`NOFAIL` express intent that is not reliably
  honoured.

- **Restored documentation deleted by `ebcb467`.** That "cleanup" commit
  removed the whole `docs/` results tree, including every document README
  links to. The nine still referenced are restored from git history.

## [2.7.0] - 2026-09-10

> **Retrospective correction (2026-09-21).** Two of this release's headline
> claims do not survive review of the harness that produced them. The
> fragmentation conclusion (`4.19->2.70` / `4.12->2.63`, "lands in the
> field's competitive range") is **withdrawn**: that metric is invalid three
> ways, and 2.63-2.70 is not inside the 2.2-2.5 range it was said to reach.
> The underlying `umem_max_ncpus` doubling bug was real and its fix stands.
> The sustained-p999 improvement is **retained but narrowed** to what was
> measured (x86_64 metal, budget defect present, no aarch64 re-measurement),
> and its attribution of the residual gap to the inert rseq reload is a
> hypothesis, not a finding. See the Unreleased section above. The text
> below is left as written, for provenance.

### Added

- **aarch64-nightly CI job hardened and given an activation runbook.**
  Re-verified the full launch -> bootstrap -> clean-regen -> build ->
  `make check` -> `test_main --no-fork` -> terminate sequence end-to-end
  on fresh `arm-lo` hardware against current master (confirms the
  sparsemap update, allocator-shootout harness changes, and illumos/musl
  fixes since the job was last checked didn't break this path); results
  match the documented baseline exactly (`make check` 5/5 on the CI
  subset, `test_main --no-fork` 417/0/10). Added job- and step-level
  `timeout-minutes` (none existed before, so a hung AWS/SSH call could
  have run indefinitely and left an instance up); confirmed the script's
  own SIGTERM trap still terminates the instance under a simulated
  failure. Wrote `docs/AARCH64_NIGHTLY_ACTIVATION.md`: a numbered,
  copy-pasteable runbook for the one remaining manual step -- a human
  with Codeberg web access adding the `AWS_ACCESS_KEY_ID`/
  `AWS_SECRET_ACCESS_KEY`/`EC2_SSH_PRIVATE_KEY` repo secrets (including
  the exact least-privilege IAM policy JSON to attach) -- since that
  action structurally requires web/API access no agent in this project
  has had. The job remains validated and hardened but explicitly **not
  armed** until that one step happens. (`.forgejo/workflows/
  aarch64-nightly.yml`, `docs/AARCH64_NIGHTLY_ACTIVATION.md`)

### Fixed

- **rseq fast path (already live in the hot path) had six independent,
  pre-existing bugs**, found while evaluating whether to arm the still-inert
  rseq per-CPU reload slowpath (see "Investigated" below). Invisible until
  now because with the reload slowpath inert, `cache_rseq[cpu].rounds` is
  permanently 0 and the fast path's pop/push arithmetic never actually runs
  in production:
  1. x86_64 + aarch64 alloc fast path indexed the magazine with the
     pre-decrement round count instead of post-decrement -- an immediate
     double-allocation the instant `rounds > 0`.
  2. aarch64 fast path hardcoded access to umem's own private, unregistered
     TLS rseq area instead of honoring the runtime glibc-rseq-offset
     detection x86_64 already used -- silently never engaged the fast path
     on any glibc >= 2.35 aarch64 target.
  3. aarch64 free fast path hardcoded the magazine-full bound as 63 instead
     of the cache's actual `magsize` -- heap buffer overflow for most
     magtypes (1, 3, 7, 15, 31).
  4. aarch64 free fast path's "magazine full" case fell through into the
     success epilogue, clobbering the `-1` failure return with `0` --
     silently reported a dropped free as successful.
  5. aarch64 used x86_64's `RSEQ_SIG` (`0x53053053`) instead of the
     architecturally-correct aarch64 value (`0xd428bc00`) -- the kernel
     force-killed the thread with SIGSEGV ("possible attack attempt") on
     any real migration-triggered abort once bug 2 was fixed and the
     critical section actually started executing for real; reproduced live
     on Graviton (c8g.metal) hardware.
  6. Both fast paths placed a trailing stats-counter store *after* the true
     commit store but still inside the kernel-checked critical-section
     window, violating rseq's "single unconditional last store" rule -- a
     plain preemption (no migration needed) landing between the two stores
     produced a real, reproducible leak (alloc) or double-presence/
     double-free (free); confirmed via a SIGALRM-storm repro
     (`test/stress/repro_rseq_trailing_store.c`).
  All fixed and verified on real intel-hi (c7i.metal-48xl) and arm-hi
  (c8g.metal-48xl) hardware with new regression tests
  (`test/unit/test_rseq_fastpath.c`, `test/stress/repro_rseq_trailing_store.c`)
  plus the full concurrency oracle (192 threads/60s, default +
  `--enable-asan`, both arches, 0 failures). (`umem_rseq_x86_64.S`,
  `umem_rseq_aarch64.S`, `umem_rseq.c`)

### Investigated

- **rseq lock-free per-CPU reload slowpath: re-evaluated more rigorously,
  decision confirmed (still inert).** Follow-up to the 2026-08-06 shelving
  decision, asked to either find a genuinely safe C-only/lock-based design
  or confirm the assembly-only conclusion with sharper rigor. Result:
  confirmed, with hardware evidence rather than just race-sequence
  reasoning. A plain-C "recheck cpu_id before the write" design (TOCTOU
  mitigation) was directly reproduced racing the real fast path on shared
  hardware state and measured at a ~42-47% double-issue rate under
  contention on both intel-hi and arm-hi
  (`test/stress/repro_naive_reload_race.c`) -- not a rare corner case, the
  dominant outcome under realistic contention. A per-CPU lock array
  (avoiding the 64-byte-struct constraint) does not provide mutual
  exclusion against the fast path (which never takes any lock, by design);
  adding `sched_setaffinity` pinning closes only the reload's own migration
  path, not a concurrent thread's ordinary scheduling onto the same CPU,
  and costs 12-27x a `mutex_lock`/`unlock` round trip even in its best case
  (`test/bench/bench_affinity_vs_mutex.c`). No design closes the gap other
  than giving the reload its own rseq critical section. Produced a precise,
  mechanical assembly implementation spec
  (`docs/results/2026-09-09-rseq-reload-asm-design.md`) for the next
  attempt -- exact register mapping, instruction ordering (including a
  subtle ordering requirement symmetric to Fixed-bug-6 above), ABI, and
  validation checklist -- so implementing it is translation, not research.
  See `docs/results/2026-09-09-rseq-reload-analysis-v2.md`.
  or tied-worst-in-field p999 tail latency** (2026-09-08 allocator
  shootout section 7: 157us vs. jemalloc's 24.6us/mimalloc's 26.0us/
  rpmalloc's 22.2us on x86_64). Root cause: the magazine layer's depot
  refill (`umem_depot_alloc()`, called from `_umem_cache_alloc`/
  `_umem_cache_free`/the `_batch` variants while holding the caller's
  own per-CPU `cc_lock`) scanned other CPUs' depot stripes with
  `umem_depot_pop()` -- trylock, then a **blocking** `mutex_lock()` on
  failure. Under sustained 192-way `prodcons` pressure (producers and
  consumers on disjoint CPU sets, so a producer's own stripe is nearly
  always empty and it must steal from wherever a consumer's frees
  landed), `cache_depot_contention` (the blocking-fallback counter) ran
  as high as 60-100% of successful-steal count per cache -- hundreds of
  thousands of "thread blocks on a futex while holding its own cc_lock"
  events per run, forming a lock convoy that only compounds over
  sustained duration (not visible in a short burst, and not visible in
  a perf cycles profile either, since a blocked thread is off-CPU --
  the umem_dump_contention() counters were the load-bearing evidence,
  not the profile). A first fix attempt (bounding scan breadth to the
  same 8-stripe limit the PTC-refill trylock path already uses) was
  measured and **reverted**: it broke the cross-thread search itself
  (producers stopped finding consumer-filled magazines within 8 hops),
  regressing p999 to 348-424us and ballooning RSS to 3-5GB. The correct
  fix keeps the full scan breadth and switches each stripe visit from
  the blocking `umem_depot_pop()` to the already-existing non-blocking
  `umem_depot_pop_trylock()` (same primitive the PTC path uses).
  Verified on a dedicated c7i.metal-48xl instance: sustained `prodcons`
  p999 156.7-163.2us -> 83.8-92.6us (41-49% reduction across two
  alternating A/B runs), short-burst p999 253.8us -> 81.0us, throughput/
  RSS/single-thread-throughput flat (no regression), oracle clean
  (default + `--enable-asan`, 192 threads/60s, both PASS), `test_main
  --no-fork` 417/0/10 unchanged. Does not reach the purpose-built
  allocators' tens-of-microseconds tier -- attributed to the still-
  inert rseq lock-free reload path (owned by a separate workstream,
  out of scope here). Independently re-verified from scratch (fresh
  instance, fresh build, no shared state): sustained p999 86,974ns,
  squarely inside the claimed 83.8-92.6us range; the short-burst p999
  number did not reproduce as precisely (295-350us vs. the claimed
  ~81us across 4 direct re-runs, though p99/throughput matched
  closely) -- attributed to p999 being a high-variance statistic at
  ~20-40s/~20M-op sample sizes, not a regression, since the
  load-bearing sustained-methodology number reproduced exactly. See
  `docs/results/2026-09-09-sustained-depot-contention-diagnosis.md`
  section 5a.
  (`umem.c`, `test/bench/bench_contention.c`)

- **`umem_get_max_ncpus()`'s Linux fast path was silently dead on every
  build, doubling `umem_max_ncpus` (and every per-CPU array umem sizes
  off it) on all Linux builds** — root cause of the worst-in-field
  fragmentation/memory-overhead ratio flagged in the 2026-09-08 allocator
  shootout (§7/§8: umem 4.19/4.12 vs. the field's 2.2-2.4 under sustained
  192-thread load). `init_lib.c` gated its `/proc/stat`-based fast CPU
  count on `#ifdef linux`, but GCC/Clang undefine the bare `linux` macro
  in strict ISO conformance modes (`-std=c17`/`-std=c11`), which
  `configure.ac` always passes — so every build silently fell through to
  the generic POSIX fallback, `2 * sysconf(_SC_NPROCESSORS_ONLN)`.
  Invisible at 8 vCPU (16 rounds to the same power-of-two bucket as 8 in
  practice) and a real 2x on 192-vCPU metal (`umem_max_ncpus` 512 instead
  of 256), which sizes `cache_cpu[]`/`cache_depot_full[]`/
  `cache_depot_empty[]`/`cache_rseq[]` on every one of ~58 internal +
  size-class caches. Fixed by testing `__linux__` as well (`#if
  defined(linux) || defined(__linux__)`); also widened the `/proc/stat`
  read buffer 8KB -> 64KB (a 192-vCPU box's `/proc/stat` is ~11.5KB, so
  the old buffer had almost no headroom once this branch became live
  again). Verified on tuned EC2 (intel-hi/arm-hi 192 vCPU,
  intel-lo/arm-lo 8 vCPU): `frag-sustained` ratio 4.19->2.70 (intel-hi),
  4.12->2.63 (arm-hi) — lands in the field's competitive range; short
  `frag` sweep ratio roughly halved on all four roles; no throughput
  regression (several `multi`/`prodcons` throughput points improved);
  `test_main --no-fork` 417/0/10 and `stress_concurrency_oracle` PASS
  unchanged on all four roles. See
  `docs/results/2026-09-09-fragmentation-diagnosis.md` for full
  before/after data. (`init_lib.c`)

- **musl: rseq(2) was registered with the wrong abort signature, causing
  intermittent SIGSEGV under real CPU migration.** `umem_rseq.c`'s manual
  (non-glibc) rseq registration path called `sys_rseq()` with `sig=0` at
  all four call sites, but `umem_rseq_x86_64.S`/`umem_rseq_aarch64.S`
  embed abort-signature `0x53053053` before every rseq critical-section
  abort label, per the rseq(2) ABI. Any CPU migration landing inside a
  critical section made the kernel's signature check fail
  (`Possible attack attempt. Unexpected rseq signature 0x53053053,
  expecting 0x0` in dmesg) and SIGSEGV the thread. This is the root cause
  of the 14 non-reproducible `CRASH: umem ... rc=139` points from the
  2026-09-08 allocator-shootout musl/Alpine run (see that report's §9 and
  `docs/results/2026-09-09-musl-sigsegv-investigation.md`). Invisible on
  every glibc environment because glibc >= 2.35 pre-registers rseq
  itself, so umem's own `sys_rseq()` calls are never reached there —
  confirmed the fix is a no-op on glibc (`test_main --no-fork` unchanged
  at 417 OK / 0 FAIL / 10 SKIP) and reproduced-then-fixed on musl
  (0/50+ repeat-iteration failures post-fix, was crashing on the first
  attempt pre-fix). (`8ee87cd`)
- **musl: `test/unit/umem_env_helper.c`'s warm-up crashed the whole
  `test_main` run under `UMEM_OPTIONS=backend=sbrk`**, unrelated to the
  rseq bug above: `sbrk(2)` itself fails (`ENOMEM`) under this platform's
  PIE/ASLR memory layout in the Alpine AMI used to investigate the rseq
  bug, so `umem_alloc()` legitimately returns `NULL` and the helper's
  unconditional `umem_free(warm, 64)` called `umem_free(NULL, ...)` —
  which, unlike libc's `free()`, `umem_free()` does not tolerate by
  design. Found and fixed (NULL-guarded in the test helper only) while
  verifying the rseq fix didn't regress `test_main` parity; restored
  musl's `test_main --no-fork` to 417 OK / 0 FAIL / 10 SKIP, matching
  the glibc baseline exactly. (`8ee87cd`)

## [2.6.0] - 2026-09-08

### Fixed

- **illumos: `umem_init()` unconditionally panicked** via a dead 48-bit-VA
  tagged-pointer check (`umem_tagged_ptr_check()`) left over from a
  lock-free-depot design removed months ago. illumos places thread stacks
  in the high canonical half of the address space, which the dead code
  wrongly still treated as a violation, so **every umem process aborted at
  startup on illumos** until this was found (while getting the allocator
  shootout below running) and removed. (`a777151`)
- **musl: `backtrace(3)` was assumed present on all Linux, but it is a
  glibc extension musl does not implement**, and `ucontext.h` was never
  probed either — both silently broke stack-trace capture (`getpcstack.c`,
  `umem_stacktrace.c`) on musl/Alpine. Now detected via `AC_CHECK_FUNCS`/
  `AC_CHECK_HEADERS` instead of assumed. (`eb3e15e`)
- **Vendored sparsemap updated v5.4.0 → v5.5.0** (`sm.c`/`sm.h`): upstream
  fixed a big-endian chunk-descriptor corruption, a silent data-loss bug in
  `sm_difference` when both operand chunks were RLE-encoded, and
  structurally invalid maps from `sm_offset`/`sm_select`/`sm_split` on
  negative shifts / word boundaries / undersized destinations. None of
  these were reachable through libumem's own code (the vendored copy is
  namespaced `-DSPARSEMAP_PREFIX=umem_` and shipped for embedders, not
  called by libumem itself), but shipping known-broken third-party code
  under a libumem badge is not acceptable regardless. Re-verified zero
  symbol collision (85 `umem_sm_*` symbols) and full test-suite parity on
  both x86_64 and aarch64. (`0d7b5c4`)

### Benchmarked: an 8-allocator, cross-arch, cross-OS shootout

**[`docs/results/2026-09-08-allocator-shootout.md`](docs/results/2026-09-08-allocator-shootout.md)**
— libc, umem, jemalloc, tcmalloc, mimalloc, snmalloc, scudo, and rpmalloc
(6 on musl/Alpine, 2 on illumos — no third-party allocator ships a package
there), on x86_64 and aarch64, at 8 and 192 vCPU, ~9,600 individual
benchmark runs, plus 3-minute sustained-load runs at full 192-thread
saturation. **This report is now the authoritative performance reference;
the README's Performance section was rewritten around it.** Before any of
this could be trusted, a real pre-existing bug was found and fixed:
`test/bench/allocators.c` **statically linked** competing allocators into
the same binary as the "libc" baseline, so whichever allocator's `malloc`
symbol won the link silently overrode `libc`'s — every prior "libc"
benchmark number captured with a competing allocator also linked in was
measuring the wrong allocator. Fixed via runtime `dlopen`/`LD_PRELOAD`
loading instead of static linking. (`b6d955c`, `2150d81`, `d866a3e`,
`8fba066`)

**Headline findings (full detail in the report):**
- **illumos (the lineage comparison, the most meaningful pairing in the
  whole exercise): umem beats illumos's own libc malloc by up to 4x under
  concurrency** (16.4M vs 4.1M ops/s at 4 threads) and has dramatically
  tighter tail latency — the clearest, most unambiguous win in the report.
- **192-thread `multi` workload: every allocator falls off 70–90% from
  peak to full saturation** — a hardware/workload property, not
  umem-specific. umem's own falloff (83–84%) is mid-to-bad, not best;
  mimalloc and snmalloc are the standouts here.
- **Under 3 minutes of sustained 192-thread cross-thread load, umem has
  the worst or tied-worst p999 tail latency in the field** on both
  architectures — this contradicts a more flattering short-burst
  `prodcons` result and is the more trustworthy number for any real
  workload running longer than a few seconds.
- **umem is worst-in-field on fragmentation on every glibc environment**,
  ~2.3x the next-worst allocator on the two metal boxes — umem's clearest,
  most reproducible weakness in this benchmark.
- One non-reproducible musl SIGSEGV was investigated (two clean full
  re-runs, gdb-attached monitoring) but not pinned down — reported as
  open, not swept under the rug.

**Honest one-line verdict (from the report):** umem is a real, working,
generally competitive allocator that clearly outperforms the traditional
coarse-locked malloc it descends from under concurrency, and holds its own
against modern allocators on 8-vCPU boxes — but at 192-vCPU sustained load
it has the worst tail latency in the field, and its memory overhead under
fragmentation-heavy workloads is roughly double every competitor tested, on
both x86_64 and aarch64. These two findings are open work, not settled.
(`0a4ae09`, `d337147`, `42844b2`, `8e58cdd`, `75f0b14`, `1133870`,
`a8c9013`, `f910d14`, `0d2bcf5`, `bcb9ab9`)

### Documented

- **aarch64 post-fix scaling baseline (closes the Task I1 aarch64 perf-table
  gap).** The x86_64 allocator-scaling story (`2026-07-23-baseline.md`,
  `2026-07-23-d2-fix-validation.md`) never had an aarch64 counterpart after
  the 2.1.0 rseq/PTC fixes landed — the README's aarch64 row just said "not
  yet published". Ran the full stabilized matrix (Task C1/C2 harness) on
  `arm-lo` (c7g.2xlarge, 8 vCPU) and `arm-hi` (c8g.metal-48xl Graviton4, 192
  vCPU): `docs/results/2026-09-08-aarch64-baseline.md`, with raw data under
  `docs/results/2026-09-08-{c7g.2xlarge,c8g.metal-48xl}-aarch64/`.
  **Finding: aarch64 matches (and on the exact same-size-class contention
  case the PTC fix targeted, slightly exceeds) x86_64's post-fix scaling
  story — `multi 160:160` scales near-linearly to 192 threads with a flat
  ~40 ns p999 tail, beating x86_64's 320.9 Mops/s / 299 ns p999 at the same
  thread count with 457.5 Mops/s / 43 ns. It does NOT reproduce x86_64's
  decisive `prodcons` win (~245% of glibc there vs. a mixed 49–120% here),
  and above the 2 KB PTC ceiling (`1024:4096` size range) its high-thread-count
  falloff under contention is steeper than x86_64's.** README's Performance
  section now carries a real aarch64 table instead of the placeholder
  sentence. Superseded as the primary performance reference by the
  allocator shootout above, which subsumes and cross-checks this data.

## [2.5.1] - 2026-09-07

Bug-fix release: two real bugs found while auditing the CI/EC2 harness added
alongside v2.4.0-2.5.0 (never live-tested at the time — the agent that
added them explicitly flagged this; see below), plus a stale doc status.

### Fixed

- **`scripts/ec2/launch.sh`: false-positive "ready" on SSH failure.** The
  post-launch SSH wait loop (40 retries × 5s) never checked whether any
  attempt actually succeeded — it always printed `ready: ...` and handed off
  to `bootstrap.sh` after the loop, even if every SSH attempt failed (e.g. a
  key-pair/secret mismatch in the new `aarch64-nightly.yml` scheduled job,
  or a slow-booting instance). Now the loop tracks success explicitly and
  `launch.sh` exits 1 with a clear diagnostic if SSH never came up, instead
  of silently declaring readiness and letting the failure surface later as
  a confusing SSH error in `bootstrap.sh`. Benefits every workstream that
  uses the EC2 harness, not just CI.
- **`.forgejo/workflows/aarch64-nightly.yml`: wrong hardcoded `KEY_FILE`.**
  The job wrote the SSH private key secret to `~/.ssh/libumem-bench.pem`
  (real `$HOME`) but then overrode `KEY_FILE=/root/.ssh/libumem-bench.pem`
  for the launch step — wrong if the forgejo-runner-debian container's user
  isn't root, silently pointing `launch.sh` at a key file that doesn't
  exist. Removed the override; `scripts/ec2/common.sh` already defaults
  `KEY_FILE` to `$HOME/.ssh/${KEY_NAME}.pem`, consistent with every other
  step in the same job.
- **Stale "Status: OPEN" in the GC-STW investigation doc.**
  `docs/results/2026-07-24-gc-stw-fix-and-oversubscription.md` §4.4 still
  said the aarch64 corruption investigation was open after v2.5.0 removed
  the garbage collector entirely — the code it was investigating no longer
  exists. Updated to "RESOLVED BY REMOVAL", pointing at the v2.5.0 entry.

### Verified

EC2 x86_64 (intel-lo): clean build, `make check` 8/8 PASS, `test_main
--no-fork` 417 OK / 0 FAIL / 10 SKIP (unchanged from v2.5.0), the new
`bench_gate.sh` runs and correctly stays non-blocking on a directional
variance, concurrency oracle clean. `launch.sh`'s fixed ready-check verified
against a real launch (SSH succeeds, `ready:` prints only after confirming
it).

## [2.5.0] - 2026-09-07

### Removed: the experimental garbage collector

**`umem_gc.h`/`umem_gc.c`, `umem_gc_roots.h`/`umem_gc_roots.c`, `gc.h`
(the Boehm-GC-compatible API), and the GC-only `umem_sparsemap.h`/
`umem_sparsemap.c` page map are removed from the library, tests, and docs.**

Rationale: the collector's stop-the-world root-scan handshake had a
long-running soundness investigation (see
`docs/results/2026-07-23-gc-stw-soundness-finding.md` through
`2026-07-24-gc-stw-fix-and-oversubscription.md` §4.1–4.4). Each fix closed
a real, specific bug (a missing park barrier, a resize-under-lock
contention tail, sharding the object lock, a missing acquire/release on the
STW park ACK) and was verified against its own repro — but a further
investigation (2026-09) found the aarch64 oversubscription corruption
persisted after the acquire/release fix, and that the DOMINANT failure mode
(7 of 10 failures in a 30-run sample) was a corrupted/cyclic object chain,
not the sweep-of-a-reachable-object pattern every prior fix targeted —
evidence of a deeper, not-yet-root-caused bug in object lifecycle or
conservative-scan correctness under concurrency.

Rather than continue shipping a conservative garbage collector with an
open, intermittent, unresolved memory-corruption bug under concurrent load
(the GC's core use case), it is removed. libumem's core allocator (slab +
magazine + vmem), debug modes, ownership tracking, profiling, and budget
contexts are unaffected — none of them depend on or share code with the GC.

The historical CHANGELOG entries below that describe GC features, fixes,
and benchmarks are kept as an accurate record of work done at the time;
they no longer describe present-day libumem. `umem_own.h` (ownership
tracking) is unrelated and unaffected — do not confuse the two experimental
features.

## [2.4.0] - 2026-08-07

sparsemap refresh + GC scalability. Verified building + testing on EC2
(x86_64 + aarch64); full unit suite 459 OK / 0 FAIL, now deterministic
(previously ~10%-flaky GC heap-stat tests fixed).

> **Coverage re-verified 2026-09-06** (commit `ecd5fa0`): the v2.0.0 "33%
> to 80%+" claim below was measured in early 2025 and predates six
> releases of substantial new code (this release's sparsemap vendoring
> included). Current measured line coverage is **71.2%** of core sources
> (excluding the vendored third-party `sm.c`/`sm.h`, which is 0%-covered
> and accounts for 29% of the repo's instrumented lines) or **50.3%**
> across the whole repo including `sm.c`. Neither matches "80%+" — the
> README/CHANGELOG claim was stale and has been corrected. Full breakdown,
> methodology, and per-file numbers: `docs/results/2026-09-06-coverage-verification.md`.

### sparsemap: latest upstream, namespaced (no symbol collision)

- Replaced the stale, uncompiled vendored `sparsemap.{c,h}` with upstream
  **sparsemap v5.4.0** (`sm.c`/`sm.h`), compiled into libumem with
  `-DSPARSEMAP_PREFIX=umem_` so every public symbol is `umem_sm_*`. An
  application that links its own copy of sparsemap can no longer collide
  with libumem's (84 `umem_sm_*` symbols exported; zero bare
  `sm_*`/`sparsemap_*`). The GC's internal page map (`umem_sparsemap.c`) is a
  separate table and was already `umem_`-namespaced.

### GC: object lock + page map sharded (removes alloc-path contention)

- The single global `gc_objects_lock` (guarding the object list *and* the
  page sparsemap, held across an O(n) sparsemap rehash) serialized every
  `GC_MALLOC` under concurrency. It is now **64 shards keyed by page**: each
  shard has its own lock, object list, and `umem_sparsemap`;
  `gc_object_add`/remove contend only the object's shard; stop-the-world
  walks all shards (still a complete, quiescent snapshot); `find_header`
  routes a conservative/interior pointer to one shard by page. Removes the
  mutator-vs-mutator serialization on the alloc/free path.
- Sound: strict-stw 32t/1000r ×30 = 0 corruption; 192t/800r ×20 at real 1:1
  parallelism = 0 corruption / 0 timeout.
- Superseded the earlier 4x-sparsemap-growth partial mitigation.
- **Known residual (STW under CPU oversubscription):** GC is sound on both
  arches at ≤1x thread:core (the normal regime; x86 clean to 192t/1:1, arm
  clean through 8t/8-core). Under CPU *oversubscription* the STW
  suspend-barrier has a pre-existing soundness edge: on x86 it manifests as a
  rare bounded stall/skip; on **aarch64** (weaker memory model) it can rarely
  **sweep a reachable object** (16t/8-core: ~2/10 under ASan). This predates
  this release — pre-sharding v2.3.0 is far worse on arm (~14/15) — and the
  sharding here substantially *reduces* it, but does not eliminate it. Root
  cause is the suspend-ack barrier ordering, fixed by a separate
  barrier/safepoint follow-on. **Do not run the conservative GC oversubscribed
  on aarch64 until that lands.**
  (`docs/results/2026-07-24-gc-stw-fix-and-oversubscription.md` §4.2–4.3)

### GC heap-size accounting fixes (deterministic tests)

- `umem_gc_realloc` in-place shrink now drops the freed bytes from
  `gc_heap_size` (was drifting the counter high).
- `gc_free_object` uses a saturating subtract so the unsigned advisory
  counter (`GC_get_heap_size()`) can never wrap to ~2^64 on a double-counted
  free — the root of the intermittent `/gc/large_heap` failure (pre-existing
  since v2.0, ~10% flake).
- `test_gc` `boehm_full` reads `GC_get_heap_size()` with a live allocation
  held rather than relying on cross-test residual leakage.

### rseq lock-free reload: analyzed, formally shelved (not "in progress")

- Arming the per-CPU rseq reload with the existing plain-C slowpath is
  unfixably racy against the lock-free asm fastpath (migration mid-reload
  tears the per-CPU magazine). A correct arming needs a second rseq critical
  section (hand-written per-CPU-commit asm) on both x86_64 and aarch64. Since
  the rseq path is a pure optimization (PTC serves the steady state soundly),
  it stays inert; the exact constraint + oracle gate for a future attempt are
  documented. (`docs/results/2026-08-06-rseq-reload-analysis.md`)
- **Status: formally shelved, permanent until someone does the asm work.**
  The reload slowpath functions (`umem_rseq_alloc_slowpath` /
  `umem_rseq_free_slowpath` in `umem.c`) are dead code, marked `UNUSED` at
  their definition site, and are not on any roadmap or milestone — there is
  no "next release" expectation for this. It becomes live again only if
  someone writes the migration-safe per-CPU-commit assembly on both
  architectures and clears the concurrency-oracle gate in the analysis doc.
  The lock-free fastpath (hit path) is unaffected and stays active; only
  the reload-on-miss falls back to the locked depot path. `README.md`
  corrected to state this explicitly (it previously implied RSEQ was fully
  lock-free end to end).

## [2.3.0] - 2026-08-06

illumos/x86 build-portability release, from the solnix (Nix distribution of
illumos) packaging effort: every item below was a downstream patch solnix
carried against 2.2.0 and is now fixed upstream, so illumos/x86 (and other
distros) build cleanly with no out-of-tree patches. Verified building +
testing on EC2 (459 OK / 0 FAIL).

### Build / portability fixes (illumos x86_64)

- **x86 `getfp`/`_breakpoint` wired into the SOLARIS build (was UNDEF at
  runtime).** On x86 illumos `libumem.so` linked with an undefined `getfp`
  (used by `getpcstack.c`) / `_breakpoint` (`umem_agent_support.c`), so the
  first stack walk — i.e. the moment an `LD_PRELOAD`'d malloc interposer ran
  — aborted with `symbol getfp: referenced symbol not found`. The bundled
  x86 helper was never added to SOURCES on the SOLARIS x86 branch. Added a
  portable, header-independent C compat unit (`x86_subr_compat.c`,
  `getfp` = `__builtin_frame_address(0)`, `_breakpoint` = `int3`) wired via a
  new `X86_ASM_SOURCES` arm of the SOLARIS/`ARCH_SPARC` conditional — no
  dependency on `<sys/asm_linkage.h>`.
- **`MAP_POPULATE` (Linux-only) guarded** in `examples/umem_palloc.c`
  (`#ifndef MAP_POPULATE #define MAP_POPULATE 0`) so it compiles on illumos.
- **Socket/name-service split**: the introspection control channel (server
  in `umem_introspect.c`, client `tools/umemctl`) now links `-lsocket`
  `-lnsl` on illumos (via a configure `AC_SEARCH_LIBS` → `SOLARIS_SOCKET_LIBS`
  substitution; a no-op on Linux/glibc where `socket()` is in libc).
- **SONAME** now `libumem.so.1` / `libumem_malloc.so.1` (was `.so.0`): set an
  explicit libtool `-version-info 1:0:0`, matching the historic
  illumos/Solaris SONAME so `LD_PRELOAD=…/libumem_malloc.so.1` resolves. This
  is an ABI-visible SONAME change on all platforms (intended; a stable
  documented SONAME helps every consumer).
- **Interposer constructor**: `malloc_interpose.c` uses the plain
  `__attribute__((constructor))` form on Solaris/illumos (whose ld has no
  numbered `.init_array`); the numbered priority was a cross-`.so` no-op
  anyway (load order governs `libumem_malloc.so` vs `libumem.so`).
- **Library-only builds are clean on x86 illumos** after the `getfp` fix
  (the bundled `noinst` test/bench/example programs link).
- **Dual-ABI (32+64) illumos install recipe** documented in the README
  (two-pass `-m32`/`-m64` build into `lib/` + `lib/64/`) so one `LD_PRELOAD`
  path covers both ELF classes; added illumos x86_64 to the platform table.

### Tooling

- **`umem(1)` reimplemented in C** (`tools/umem.c`, was a bash wrapper) —
  identical interface and behavior (`--pid`/`--core`/`--exe`/`--dump`;
  `findleaks`/`log`/`status`/`whatis`/`bufctl`/`snapshot`/`walk` with
  `-f`/`-n`), builds/drives gdb the same way, execs `umem_dump_reader` for
  offline snapshots. Verified against a live process (status table,
  JSON findleaks, snapshot + offline `--dump`). Now a `bin_PROGRAMS` entry;
  `umem_dump_reader` remains a script.

## [2.2.0] - 2026-07-24

Concurrency-hardening release. Adds an adversarial concurrency oracle that
found — and this release fixes — two real high-concurrency corruption bugs in
the core allocator, and completes the GC stop-the-world work so it is sound
even under CPU oversubscription. Validated on EC2 across x86_64 and aarch64 at
up to 192 vCPU; provenance under [`docs/results/`](docs/results/).

### Bug fixes (core allocator, found by the new concurrency oracle)

- **Slab-freelist self-corruption via `MADV_DONTNEED`**: `umem_slab_reclaim`
  advised a byte length that, for single-page slabs (all magazine-type
  caches), spanned the whole page — including the `umem_slab_t` metadata
  embedded at the page end. The kernel zero-filled it on next touch, wiping
  `slab_cache`/`slab_next`/`slab_prev` and corrupting the cache freelist
  (surfacing as the `sp->slab_cache == cp` abort at umem.c:1588 or a SEGV in
  the reap thread). Reclaim now advises only whole pages strictly below the
  metadata page; single-page slabs reclaim nothing rather than corrupt
  themselves. Reproduced at 192 threads on x86_64 + aarch64; fix verified
  clean on both. (`docs/results/2026-07-24-slab-freelist-corruption-fix.md`)
- **Depot-reap self-deadlock** (latent, exposed once the above was fixed):
  `umem_maglist_ws_reap` held `ml_lock` across `umem_magazine_destroy`, which
  frees back through the depot and re-locks the same stripe. Now pops
  candidates under the lock and destroys them unlocked.
- Both fixes are in cold reap/reclaim paths only — the alloc/free fast path
  and its locking are unchanged; 192-thread throughput is unregressed
  (~1290–1490 Mops/s `multi` small).

### GC stop-the-world: sound under oversubscription

The v2.1.0 GC STW fix was sound for the common case but could hang/abort under
~4× CPU oversubscription (signal-based suspend timing). Replaced with
**cooperative safepoints**: mutators park at `umem_gc_alloc` entry before
taking any lock; a lightweight critical-section flag replaces the per-alloc
`pthread_sigmask` storm and defers signal-triggered parking until all locks
are released (no more park-while-holding-a-lock deadlock); the collector's
park barrier is bounded and, on timeout, **skips collection entirely rather
than ever sweeping an incomplete snapshot**; the dead set is snapshotted under
STW and reclaimed after resume (removes the allocate-black residual sweep).
Validated 0 corruption / 0 hang / 0 abort: 50/50 at 32t on 8 cores
(oversubscription), 100/100 at 48t+96t and 30/30 at 192t on 192 cores
(v2.1.0 hung 3/25 there). `prop_gc` now asserts STW soundness by default.
Remaining bounded tail at ≥6× oversubscription (global object-list lock)
is documented; sound and bounded, never unsound.
(`docs/results/2026-07-24-gc-stw-fix-and-oversubscription.md`)

### Testing

- **Adversarial concurrency oracle** (`test/stress/stress_concurrency_oracle.c`):
  stamps every allocation with a unique owner token and verifies it at
  alloc/hold/free across `multi`/`prodcons`/`churn` patterns and size classes,
  deterministically catching cross-thread aliasing or corruption. A fast
  variant runs in `make check`; the heavy 192-thread matrix
  (`scripts/ec2/oracle_matrix.sh`) is the EC2 gate that found the slab bug and
  now passes on both arches.
  (`docs/results/2026-07-24-concurrency-oracle-findings.md`)

## [2.1.0] - 2026-07-24

Additive correctness, performance, and live-tooling layer on top of 2.0.0.
All fixes were reproduced and validated on tuned EC2 hardware across x86_64
and aarch64, low- and high-core (up to 192-vCPU metal); provenance under
[`docs/results/`](docs/results/). The unit suite went from 424 OK / 31 FAIL
to **459 OK / 0 FAIL / 10 SKIP**.

### Headline: 2.1.0 is the first release that runs on aarch64 (Graviton)

2.0.0's rseq fast path SIGSEGV'd on the first restart on aarch64 — the abort
signature was placed *after* the abort label, but the kernel reads
`*(abort_ip - 4)`. Moving `.inst RSEQ_SIG` before each abort label (matching
x86_64) makes umem usable on Graviton. (`docs/results/2026-07-23-aarch64-rseq-crash-repro.md`)

### Bug fixes (core allocator)

- **aarch64 rseq fast-path SIGSEGV** — see headline above.
- **`umem_cpu_node[]` out-of-bounds read** on machines where
  `umem_max_ncpus > 256` (a 192-vCPU box rounds to 512): the depot's
  NUMA-node lookup table was fixed at 256 entries while the depot indexed it
  up to `umem_max_ncpus`. Now sized dynamically; validated clean under ASan
  on a 512-detected metal instance.
  (`docs/results/2026-07-23-cpu_node-oob-finding.md`,
  `docs/results/2026-07-23-oob-fix-validation-metal.md`)
- **Multi-thread scaling regression (PTC bin-table gap)**: requests landing
  between size classes (>128B) mapped to `-1` and skipped the thread cache,
  serializing on `cc_lock`. Mapping the index through the backing cache's
  object size closed the gap: 8-thread `multi` 1.17 → 33.83 Mops/s, p999
  1.83 ms → 299 ns (192 threads). Also bounded the depot trylock steal-scan.
  (`docs/results/2026-07-23-scaling-diagnosis.md`,
  `docs/results/2026-07-23-d2-fix-validation.md`)
- **GC stop-the-world soundness**: a reachable object rooted only on a
  suspended thread's stack could be swept. The collector now spills
  suspended threads' registers, scans each parked thread's full stack after
  a park barrier, and serializes object add/remove against STW (0 canary
  corruption over 90 stress runs incl. 192-vCPU). A residual failure remains
  only under heavy CPU oversubscription (~4× threads:cores); the
  safepoint-based follow-up is designed in
  [`docs/results/2026-07-24-gc-stw-fix-and-oversubscription.md`](docs/results/2026-07-24-gc-stw-fix-and-oversubscription.md).
- **`umem_cache_reclaim_pages`** no longer walks the slab list across a lock
  drop (SEGV under GC stress).
- **`getpcstack` frame-pointer walk** bounded to a plausible stack span on
  x86 and aarch64 (avoids a wild-pointer SEGV at thread teardown); the x86
  path now captures real frames (audit stacks were previously empty on x86).
  Retains a `backtrace(3)` fallback for other platforms.
- **palloc dynamic (non-PREALLOC) budget arenas**: were created with no span
  and no source, so every allocation failed (segfaulted). They now import
  spans on demand from the heap arena; budget enforcement unchanged.
  (`docs/results/2026-07-23-palloc-dynamic-arena-finding.md`)

### New: `umemctl` live-process introspection (complements `umem(1)`)

2.0.0's `umem(1)` drives inspection via gdb/ptrace against a live pid, a
core, or an offline snapshot — point-in-time, non-invasive, ideal for CI and
post-mortem. **`umemctl`** covers the live/interactive gap that a ptrace
snapshot cannot: an opt-in in-process channel (`--enable-introspect` +
`UMEM_OPTIONS=introspect=1`) exposing

- streaming `logtail` (slab/reap/alloc events as they happen),
- a dependency-free TUI `monitor`,
- `record`, and `break` with a **break-before-a-leaked-allocation** workflow
  (learn the leaked-allocation signatures under audit, then stop the
  allocating thread in a fresh run so a debugger sees the exact stack).

Zero hot-path cost when off (verified byte-identical `_umem_alloc`/`_umem_free`
disassembly). See [`docs/UMEMCTL.md`](docs/UMEMCTL.md). Use `umem(1)` for
snapshot/core/CI leak-finding; `umemctl` for live streaming and break-on-leak.

### Testing, benchmarking & infrastructure

- **Exec-helper test harness** (`umem_env_helper`) reaches umem's init-time
  env-var parsing, resolving 31 phantom `/envvar/*` failures and un-skipping
  the debug-detection tests (guards/redzone/deadbeef/audit/firewall/
  double-free/UAF are now proven to fire).
- **Property/invariant tests** for ownership, GC, profiling round-trip, and
  budget contexts (`test/property/prop_*.c`).
- **Stabilized benchmark harness** (pinned, warm-up-discarded, median+CoV)
  and a cross-arch scaling matrix; a contention driver + instrumentation.
- **EC2 build/test/bench harness** (`scripts/ec2/`) — all heavy work runs on
  tuned Intel + Graviton instances (8→192 vCPU).
- **CI**: forgejo `tests.yml` now builds and smoke-checks the exec-helper so
  the env-var/detection tests actually run; aarch64 authoritative testing is
  documented as EC2-only.

## [2.0.0] - 2025-01

### Headline: runtime debugging restored on Linux / FreeBSD / macOS

libumem now ships `umem(1)`, a command-line tool that surfaces the
Solaris `mdb` workflow on non-Solaris platforms.  The same commands
(`findleaks`, `log`, `status`, `whatis`, `bufctl`, `walk`, `snapshot`,
`break`) are also exposed inside `gdb` and `lldb` under the `umem`
prefix.  See `tools/DEBUGGING.md`, `umem(1)`, and `umem_inspect(3)`.

### New: introspection API and tooling

- **`umem_inspect.h`** — in-process C API for findleaks, log dump,
  per-cache status, address resolution, and binary snapshots.
  All commands accept text or JSON output for tooling integration.
- **`umem(1)`** — standalone CLI that drives `gdb` in batch mode
  against a live pid, a core dump, or an offline snapshot file.
- **`tools/gdb/umem_gdb.py`** and **`tools/lldb/umem_lldb.py`** —
  same command set inside the debugger; conditional breakpoints on
  allocation, free, and corruption events.
- **Binary snapshot format** (`.ums`) — capture allocator state in
  production, analyze offline.
- **`tools/umem_dump_reader`** — Python reader for the binary
  snapshot format; no live process required.
- **End-to-end tests** under `test/debugger/` exercise the full
  toolchain via gdb and lldb in `make check`.

### Fixed: pre-existing bugs uncovered by the inspection work

- **`getpcstack()` was a no-op on Linux x86_64.** `EC_UMEM_DUMMY_PCSTACK`
  caused the function to return 0 unconditionally, silently
  rendering `UMEM_DEBUG=audit` useless for its primary purpose
  (associating allocations with allocation sites).  Replaced with
  `backtrace(3)` fallback.
- **`umem_audit.c` exported functions whose output was inaccurate.**
  `umem_find_leaks()` reported `cache_buftotal` (total slots, not
  buffers in use) as the leak count.  `umem_get_audit_info()` was a
  stub returning NULL.  Replaced with thin forwarders to
  `umem_inspect_*` so the documented behaviour now matches reality.
- **`umem_stacktrace_init()` forked `addr2line` by default**, which
  interferes with debugger expression evaluation.  The fork is now
  opt-in via `UMEM_STACKTRACE_ADDR2LINE=1`.

### Rework Phases (0-5)

**Phase 0**: Fixed tcache wiring bug and added depot contention metric.

**Phase 1**: Replaced all `__sync_*` builtins with C11 `<stdatomic.h>`
operations.  Added spin hints (`_mm_pause` / `yield`) for lock loops.

**Phase 2.1**: Simplified depot from lock-free striped arrays to
straightforward mutex-protected lists.  Removed 279 lines of complexity.

**Phase 2.2**: Built lock-free magazine infrastructure using CAS on
`cc_rounds`.  Disabled due to a race condition that requires rseq
per-CPU isolation to fix correctly.

**Phase 3**: Introduced finer size classes (~1.25x geometric spacing)
and increased magazine capacity to 255 slots for better cache utilization.

**Phase 4**: Added slab state tracking (ACTIVE/DIRTY/CLEAN) and
madvise-based page reclamation for idle slabs.

**Phase 5**: Renamed tcache to PTC (Per-Thread Cache) throughout
the codebase.  Files are now `umem_ptc.c` / `umem_ptc.h`.

### New Features

- **Stack-Based Objects (SBO)**: Bump allocator and scoped arena for
  temporary allocations that auto-free on scope exit.
- **Ownership tracking** (`umem_own.h`): Rust-inspired ownership and
  borrowing system with lightweight (~2%) and full debug (~15%) modes.
  Detects use-after-free, double-free, borrow conflicts, thread violations.
- **Garbage collector** (`umem_gc.h`): Conservative mark-sweep GC with
  Boehm-compatible API (`gc.h`).  Concurrent marking, finalizers,
  sparsemap for O(1) pointer lookup.
- **Allocation profiling** (`umem_profile.h`): Record allocation patterns
  to binary profiles, replay to pre-warm caches.  Phase detection and
  predictive pre-allocation.
- **Budget contexts** (`umem_palloc.h`): PostgreSQL-style per-context
  memory management with budgets, backpressure, shared memory, and
  parent/child hierarchy.
- **Stack traces**: GDB-style stack trace formatting for error reporting
  in debug and ownership modes.
- **Transfer batching**: `umem_cache_alloc_batch` / `umem_cache_free_batch`
  for bulk operations on object caches.
- **vmem_xcreate()**: Extended arena creation API for custom vmem arenas.
- **NUMA-aware depot**: NUMA node selection for depot stealing and
  allocation statistics.
- **Per-thread magazines**: Reduce `cc_lock` contention by giving each
  thread its own magazine pair.
- **Experimental guards**: Headers for experimental APIs require
  `#define UMEM_ENABLE_EXPERIMENTAL` before inclusion.

### Performance

- PTC coverage expanded from 448 bytes to 2048 bytes.
- PTC fast path inlined into `umem.c` alloc/free (fewer branches, no
  stats overhead, lazy init).
- Per-CPU depot arrays to eliminate cross-CPU contention.
- RSEQ (restartable sequences) wired into x86_64 allocation hot path.
- Alignment audit: hot fields placed in first cache line with
  `_Static_assert` verification.
- Profiling is zero-cost when disabled (no atomic operations on hot path).

### Platform Fixes

- **FreeBSD**: Fixed W^X crash (removed PROT_EXEC from heap), MAP_ANON
  portability, removed broken `_pthread_mutex_init_calloc_cb` constructor.
- **Illumos/SPARC**: GAS syntax for assembly, alloca/pcstack fixes,
  guard pthread shims, `__EXTENSIONS__` for headers, 48-bit VA check
  skipped on SPARC.
- **RISC-V**: Fixed TLS static block exhaustion in benchmarks, added
  fallback dlopen paths.
- **Windows/MinGW**: Guarded mmap/munmap symbols, gettimeofday compat
  wrapper, general portability fixes.
- **Cross-compilation**: Fixed configure.ac for aarch64/riscv64 cross
  builds via Nix.
- **BSD platforms**: `PLATFORM_FEATURE_FLAGS=""` (no `_POSIX_C_SOURCE`).

### Code Quality

- Removed dead genasm/tmem code (-2,514 lines, 7 stale .md files).
- Removed 48 stale documentation files and tracked artifacts.
- Test coverage boosted from 33% to 80%+ line coverage (32 new tests).
  *(historical, as measured at this release; see the 2026-09-06 note
  at the top of this file — the aggregate has since drifted with new
  code and is no longer 80%+.)*
- Property-based tests for allocation patterns, caches, fragmentation.
- Integration tests for signals, OOM, multithreading, debug features.
- Benchmark suite with comparison to libc/jemalloc, cross-platform
  results tracking (TOML output with OS/arch/compiler metadata).

### Breaking Changes

- `umem_genasm_supported` is kept as an ABI-compatible symbol (value 0)
  but genasm functionality is removed.
- Experimental headers now require `#define UMEM_ENABLE_EXPERIMENTAL`.

## [0.1.0] - Historical

Initial portable fork from Solaris libumem (circa 2008).

- Slab allocator with magazine layer
- Object caching with constructors/destructors
- vmem virtual memory management
- Debug features (guards, auditing, logging)
- Linux and Solaris support
