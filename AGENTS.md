# AGENTS.md — working rules for libumem

Read this before touching anything. These rules come from real failures on
this project, not style preference.

## See also

This file holds the **project-specific** direction: the EC2/burner story, the
AWS-profile rotation, the shared-worktree git rules, the security threat model,
the libumem-specific evidence rules, and the current release state. The rest is
split out so it can be shared and kept current:

- **[`.github/copilot-instructions.md`](.github/copilot-instructions.md)** --
  the generic working-style and evidence rules (verify-before-workaround,
  establish-a-baseline, don't-call-failures-transient, grep-for-sibling-bugs,
  trace-via-`write()`-not-`printf`, keep-changes-focused, challenge-wrong-
  assumptions, report-incidental-findings-separately, the plans convention).
- **[`.github/skills/building_and_testing.md`](.github/skills/building_and_testing.md)**
  -- the build/test/benchmark runbook (`clean-regen.sh` + `make` in one job,
  `make check` is a smoke suite, `exit_criteria_gate.sh`, `hotpath_ab.sh`
  null-first A/B, the P8.3 quiet-rig gate, the `job.sh` pattern, which test
  targets mean what, `XFAIL_TESTS` discipline).

Kiro, Pi, Claude, and Maki all read this `AGENTS.md`; the shared
`copilot-instructions.md` is the single generic-rules file (no per-agent
mirror is maintained in this repo).

## 1. Never build, test, or benchmark on the local host

The local machine (`floki`) is for editing and git only. Every compile, test,
stress run, and benchmark runs on EC2 through `scripts/ec2/`. The build/test
runbook is in `.github/skills/building_and_testing.md`.

```sh
export AWS_PROFILE=hound            # verify first; see §2
./scripts/ec2/launch.sh    intel-lo@<worker>
./scripts/ec2/bootstrap.sh intel-lo@<worker>
./scripts/ec2/job.sh       intel-lo@<worker> start <job> <timeout_s> '<cmd>'
./scripts/ec2/terminate.sh intel-lo@<worker>
```

Roles: `intel-lo` (8 vCPU x86_64), `intel-hi` (192 vCPU metal x86_64),
`arm-lo` (8 vCPU aarch64), `arm-hi` (192 vCPU metal aarch64). Debian instances
only (`EC2_OS=debian`).

## 2. The AWS profile rotates. Verify, never assume

This burner account has rotated repeatedly (`numa` → `beef` → `bene` →
`hotdog` → `kiwi` → `woof` → `ants` → `hound`), and profile names have been
reused across accounts (373102893032 -> 170848442262 -> kiwi/830118047484 ->
kiwi/505435643998 -> woof/176550300114 -> ants/927725693124 ->
hound/820193651660 as of 2026-11-28, expired 2026-12-04 -> banjo/960095725128
as of 2026-12-15, expected to expire ~2026-12-17, defined in
~/.aws/credentials with no region, so always pass one; the old account and
its boxes are torn down on rotation).  `banjo` is SHARED with Ra, zstd-dict,
davros and postgres/box.  `hound` was SHARED: it also runs the
maintainer's other projects (libxtc in us-east-2, the whole solnix fleet in
us-west-2).  The libumem OpenIndiana host is ours, launched in us-west-2 from
solnix's lx6 OI AMI: first access used that AMI's baked key only to install
`~/.ssh/libumem-oi-20261128`, and every access since uses the libumem key.  Stale
profile names (`hotdog`, `kiwi`, `default`, ...) now resolve to whatever
instance role the HOST runs under (on werk: 492372116879, `werk-instance`),
which has no business launching libumem boxes -- an identity that answers
`sts` is not proof of the burner; check the account number.  `breakfast`
(847218423625) runs the noxu bench boxes and is not the libumem burner.  The
account also holds the maintainer's OTHER projects' instances
(libdb, libxtc, undo, dbsql, noxu-bench m8id/m8gd metal, an unnamed c7i,
freebsd audits), tagged `Owner=gburd` but NOT `Project=libumem`. That is
expected, not a stranger's: still, only ever touch `Project=libumem` **and**
the worker role you launched. A freshly rotated account has no `libumem-bench`
key pair; `launch.sh` creates one and writes `~/.ssh/libumem-bench.pem`.  At
session start:

```sh
aws sts get-caller-identity          # if this fails, probe for a live profile
aws configure list-profiles
```

The account may contain instances belonging to other people. **Only ever
touch instances tagged `Project=libumem`.** Never use `--all` blindly, and
never `--reap-idle` without reading what it would kill.

Always terminate what you launch, and confirm with an empty:

```sh
aws ec2 describe-instances \
  --filters Name=tag:Project,Values=libumem \
            Name=instance-state-name,Values=running,pending \
  --query 'Reservations[].Instances[].[InstanceId]' --output text
```

## 3. Parallel agents must use worker-scoped roles

`run-remote.sh` rsyncs the worktree with `--delete`. Two agents sharing one
role's instance silently clobber each other's sources and logs. This has
already corrupted in-flight work on this project.

Use a distinct suffix per agent: `intel-lo@ptc`, `arm-hi@frag`. Each gets its
own instance and its own remote directory (`~/libumem-<worker>`).

## 4. Build and test on EC2 → see the building_and_testing skill

The full build/test/benchmark runbook lives in
[`.github/skills/building_and_testing.md`](.github/skills/building_and_testing.md).
The one rule that must never be broken, repeated here because it is
project-critical:

**Use `job.sh` for anything slow, not bare `run-remote.sh`.** `run-remote.sh`
keeps an SSH session open for the command's whole life; a local timeout then
orphans the remote work (it keeps running on a possibly 192-vCPU box while you
believe the step ended), and re-running stacks concurrent copies that fight
over cores and produce fictitious results. `job.sh` runs `timeout(1)` and the
process-group cleanup on the remote side, logs outside the rsynced tree, and
refuses to start a job already running.

Always run `clean-regen.sh` in the **same** job as `make`; a separate
invocation re-syncs and leaves stale generated autotools files that fail with
local `aclocal-1.18`/`missing` paths.

## 5. Preserve original evidence before re-running

When something fails, `fetch` the logs before rebuilding, re-syncing, or
retrying. A later pass does not explain an earlier failure, and re-running
destroys the only record. An undiagnosed 7/8 test failure was lost this way.

Never attribute a failure to a cause you have not shown. "Probably variance"
is not a diagnosis.

## 6. Evidence rules

- A passing test proves only what it actually executes. `make check` runs ~8
  entries; it is not the comprehensive suite (see the building_and_testing
  skill and `test/README.md`).
- Distinguish PASS, SKIP, FAIL, and never-executed. Returning 0 for an
  unavailable prerequisite is a bug, not a skip.
- Record what produced a number: commit, configure flags, instance type,
  library versions, binary identity.
- Do not claim a fix works without a check that fails before it and passes
  after.
- Entering a code path is not the same as that path doing its job. The rseq
  assembly is called constantly and still serves zero magazine hits.

## 7. Code and comment standards → generic rules in copilot-instructions.md

The generic code-quality rules (keep changes focused, fix root causes at the
shared function **then grep for siblings**, comments state invariants not
narration, trace via `write()` not `printf`) are in
[`.github/copilot-instructions.md`](.github/copilot-instructions.md). The
project-specific standing points:

- If a comment claims something the code does not do, that is a bug. Several
  have existed in this tree (fork lock order, "flush all bins").
- The grep-for-siblings rule has a scar here: the v3.0.0 `errno` fix landed in
  `vmem_mmap_top_alloc()` while `vmem_mmap_alloc()` kept the identical defect,
  and the release notes claimed the class was closed. Before claiming a defect
  class is fixed, search for the same pattern and state what you found.
- Mark deliberate shortcuts with `ponytail:` naming the ceiling and upgrade
  path.
- Do not ship unsound code to hit a number. Document honestly instead.

## 7a. Security rules

libumem ships `libumem_malloc.so` as an `LD_PRELOAD` drop-in, so it can be
loaded into setuid binaries, root daemons, and network-facing servers. Assume
all three.

- **State the attacker position.** A security finding means nothing without
  one. Use: (A) setuid/setgid target, (B) root daemon, (C) attacker controls the
  environment but not the code, (D) attacker controls allocation patterns and
  buffer contents but not the environment. "Could be bad" is not a finding.
- **Never add a file, socket, or exec side effect that an environment variable
  can trigger**, without gating it on privilege. `execlp` and any other
  `PATH`-resolving exec are forbidden in library code: use an absolute path or
  do not do it.
- **File writers get `O_EXCL`/`O_NOFOLLOW`** or an explanation of why the path
  cannot be attacker-influenced. No library writer in this tree had either as
  of v3.0.0.
- **Sockets do not go in shared directories under predictable names**, and
  `stat`-then-act on a filesystem path is a TOCTOU unless you can say why not.
- **Peer authorization uses `geteuid()`**, not `getuid()`: for a setuid target
  the real uid is the unprivileged invoker.
- **Compare against glibc.** "Same as glibc" is acceptable; "worse than glibc"
  is a finding that needs a decision. libumem's unmangled in-buffer freelist
  links are currently worse (P5.4).
- **A hardening change needs a regression that demonstrates the exposure it
  closes.** Security fixes are exactly where an unverified claim is most
  dangerous, so the pre-fix demonstration rule applies with no exceptions.
- Correctness work and hardening work are different disciplines. Passing the
  correctness gate says nothing about hostile input.

## 8. `docs/` is durable

`docs/` holds plans, results, and runbooks under version control. Generated
Doxygen output goes to `doxygen-out/`. `make clean` must never delete
`docs/` — it used to, which is how the documentation tree was lost.

## 9. Git

Codeberg remote `origin`, branch `master`, fast-forward only, never
force-push. Conventional commits. Commit promptly so parallel agents do not
lose work; a mid-session reset by another agent has already destroyed
uncommitted edits.

### Shared-worktree rules (all learned from real damage here)

This is ONE working tree with several agents editing it at once. Therefore:

- **Never `git add -A`, `git add .`, or `git commit -a`.** Add your own paths
  explicitly. An `git add -A` swept another agent's half-finished header into
  an unrelated commit and produced a broken-build sha on `master`.
- **On a file another agent is also editing, `git add <path>` is NOT enough
  either** — it stages the whole file, including their uncommitted hunks. This
  happened on `umem.c`: an agent staged only its own path and still swept a
  second agent's in-flight `umem_secure_mode()` gate into its commit, briefly
  breaking the build. On a contended file use `git add -p`, or stage an explicit
  blob, and check `git diff --cached` before committing. If you discover you
  swept someone else's work, commit a correction on top — do not reset or amend.
- **The index is shared too: plain `git commit` commits everything anyone has
  staged.** `git add <your path>` followed by `git commit` swept four files
  another agent had already staged into an unrelated commit (`286cd75`). Always
  commit with explicit paths (`git commit <paths>`, which implies `--only`), and
  run `git diff --cached --stat` immediately before committing: anything listed
  that you did not stage is someone else's.
- **Never `git reset`** (soft or hard), and never `git checkout -- .`. Another
  agent's commit can be HEAD at any moment; a `git reset --soft HEAD~1`
  removed someone else's commit from the branch (recovered from reflog). To
  undo your own commit, `git revert` it or commit a correction on top.
- **Never amend or rewrite a commit that is not the tip you just made**, and
  never rewrite once anyone has committed on top. A bad sha in the log is much
  cheaper than rewritten shared history.
- **Re-read a file before editing it** if another agent may own part of it; a
  commit may have landed since you last looked.
- **Verify against committed refs, not the working tree.** Use
  `scripts/ec2/verify-isolated.sh <role> <ref> ...`, which ships
  `git archive` (committed content only). A plain `run-remote.sh` sync
  measures everyone's in-flight edits at once, and results obtained that way
  cannot be attributed to any commit.
- **Do not verify against a tree with another agent's files reverted.** That is
  its own contamination. If their commit blocks you, say so and wait or fix
  the specific breakage.
- If you break the shared build, fix it or report it immediately. Everyone
  else is blocked until you do.

## 10. Current state: v4.4.3

v4.4.3 (2026-12-15): `make check` passes in the Nix sandbox (80 / 60 PASS /
20 SKIP / 0 FAIL on a 48-CPU builder), and the flake's native build runs it
(`doCheck`).  `test_writer_nofollow` no longer needs perl;
`test_cache_footprint` runs its footprint arm at 8 CPU slots, because above
16 slots P6.4's page rounding is invisible and the old limit (128 B per
slot; the real cost is ~450 B) failed correct builds.  38 KB per cache at 64
slots is expected.  v4.4.2 (same day) fixed the flake: no deprecated
`stdenv.is*`, `nix flake check --all-systems` clean for the first time,
flake.lock updated; and the 32-bit ARM assembly of the riscv64 rseq file.
Neither release changed library source.  Both qualified on c7i/c7g Debian
(burner `banjo`), UltraSPARC and RISC-V (`test_norseq` only); FreeBSD's host
was offline and there was no Mac host.  The GitHub mirror's CI still fails
two jobs: FreeBSD 14.1 VM (`umem_test2`/`3` segfault, not on 15.1) and
TSan's report of `umem_init_thr` read without the lock.

v4.4.1 (2026-12-02) is the macOS release.  `make check` passes there for
the first time (EC2 mac2-m1ultra.metal, macOS 26.7.3: 80 / 49 PASS / 31
SKIP / 0 FAIL), and porting it found three library defects: the error-log
formatter used libc's `vsnprintf()`, which takes the locale lock on macOS,
so a signal handler's refused `free()` crashed the process (the library now
formats with its own async-signal-safe formatter, on every platform); macOS
`madvise()` keeps freed spans' RSS and data (now a `MAP_FIXED` remap, as on
FreeBSD); and the audit stack walk had no stack bounds on macOS arm64 (P5.9
was open there).  It also fixes 4.4.0's Known `memalign()` slowness, which
was every mmap heap's, not illumos's: each heap growth walked the whole span
list (O(N^2) for N held oversize/memalign allocations;
`test_heap_grow_walk`).  Tests that read `/proc/self/maps` had passed
vacuously off Linux; `test/portable_meminfo.h` now reads RSS and map counts
on FreeBSD, illumos and macOS.  Qualified at the tag on c7i/c7g Debian 13,
FreeBSD 15.1, OpenIndiana x86_64, UltraSPARC and macOS; not on RISC-V, whose host (lixr)
was offline for the window: shipped without it by maintainer decision.
Known: the rseq per-CPU layer runs single 16-64 KiB allocations at 0.30x
(x86) / 0.43x (arm) of `norseq` (each slot refill goes through the depot's
stripe scan); calling the riscv64 rseq paths was built, validated and
reverted for that reason, so `test_norseq.sh` still fails on riscv64.  macOS
has no `LD_PRELOAD` drop-in (link `-lumem_malloc`), and its lldb tests SKIP
over ssh (attach needs an authorized user).  EC2 Mac: allocate a dedicated
host by trying every (type, AZ) offering -- most return
UnsupportedHostConfiguration (mac2-m1ultra.metal in us-east-1d worked); the
host bills for at least 24 h and is released only after its instance's
scrub.  The account enforces IMDSv2: launch with `HttpTokens=required`.

v4.4.0 (2026-11-30) is the illumos and FreeBSD release.  illumos: every
thread shared one per-CPU cache (`thr_self() >> 12` is 0 there; now
`getcpuid()`), the sbrk heap raced libc's own break (now libc's locked
`_sbrk_grow_aligned()`), `MADV_DONTNEED` kept freed spans readable (now
`MADV_PURGE`), and the mmap heap stays the default (ADR-0006).  FreeBSD: the
same span discard is a `MAP_FIXED` zero-fill remap (its advice keeps RSS and
data), two condvars libthr allocated lazily inside the allocator are
initialized in the constructor, and the suite builds and passes.  Everywhere:
the 4.3.3 race fix had let umem_init() deadlock against its own update thread
(`test_init_update_thread_malloc.sh`), and span-table coalescing lands.  macOS
builds (PR #12; suite not ported).  Qualified at the tag's commit on
c7i/c7g Debian 13 (gate_failures=0), FreeBSD 15.1, OpenIndiana x86_64,
UltraSPARC illumos and RISC-V.  Known, accepted for 4.4.0: `test_norseq.sh`
fails on riscv64 because umem.c's rseq call sites are compiled for x86_64 and
aarch64 only, so the hardware-validated RISC-V rseq asm is never called (the
allocator takes the cc_lock magazine path, correct but not lock-free).
The sparcv9 interpose-ratio bar is gone: on UltraSPARC the pre-P8.3
interposer scores higher than the current one, and byte-identical copies of
one build range 0.12-0.29, so the probe reports and SKIPs there.  Lesson from
this round: FreeBSD's timeout(1) sends SIGTERM, which a deadlocked process
ignores (a run hung 40 h); every remote run goes in the background with a
SIGKILL watchdog and is polled.

v4.3.3 (2026-11-25) fixes `malloc()` returning NULL/ENOMEM (and illumos
`memalign()` segfaulting) when threads race a process's first allocations
under `LD_PRELOAD`: every thread except the initializer now calls
`umem_init()` instead of a once-only flag letting losers fall into the
bootstrap tables.  It also fixes the FreeBSD 14 build (`malloc_usable_size`
const) and two OpenIndiana test build breaks.  Regression
`test/stress/test_first_alloc_race.sh`.  The interposer's `malloc()`/`free()`
are UMEM_HOT_ALIGN now: an unrelated edit earlier in malloc_interpose.c moved
`free()` and cost 0.22 -> 0.14 on the SPARC ratio probe.  Still owed from
the OpenIndiana x86 report, which needs that host (mig1/ants project):
`test_first_alloc_small_stack` failing for the libc control too, the x86
illumos interpose-ratio bar, and `test_findleaks_rseq` not SKIPping.

v4.3.2 (2026-11-05) fixes `UMEM_DEBUG=audit`/`default` aborting or
deadlocking under `LD_PRELOAD` on Linux: `getpcstack()` must never allocate
(it runs inside vmem with locks held), and its stack-bounds lookup now reads
`/proc/self/maps` with `open`/`read` instead of `pthread_getattr_np()`.
Regression `test/security/test_audit_reentry.sh`.  Known and undiagnosed:
`test_norseq.sh` fails on the RISC-V host (rseq enabled, 0 allocations
served), before and after this release.

The correctness work is done: the ten reachable defects the 2026-09-21 review
found in default paths are fixed, each with a demonstrated pre-fix failure on
both architectures, and the measurement machinery that hid them is repaired.
The Linux ~5 GB heap ceiling is fixed (v3.2.0, both halves: UMEM_MIN_SLAB_*
and UMEM_MIN_QCACHE_SLAB). The 2026-09-26 tool review (T1-T14) is closed:
the live-heap debugging tools -- gdb/lldb `umem break`/`umem events`,
`umem_inspect_set_event_cb()`, `umemctl break` -- fire on every allocation
path with no fast-path cost while disarmed (v3.3.3). The vendored sparsemap
is gone and the soname is `libumem.so.2` (v4.0.0); `libumem_malloc.so.1` is
unchanged.

**Phase 5 security hardening is complete.** The 2026-09-22 audit's Critical
and three High issues, the 2026-09-24 audit of the v3.2.0 delta, and the two
v3.3.1 follow-ups are all fixed, each with a regression that demonstrates the
pre-fix exposure and passes after, on x86_64 and aarch64. See the Phase 5
status table in `docs/plans/2026-09-21-production-readiness.md`; every row is
FIXED and the exit criteria are met.

**Portability layer and hardware validation (v4.0.0-v4.2.2).** A PAL/AAL
abstraction (`pal/`, `aal/`) was carved out as a behaviour-preserving refactor
(fast path +0.00 % both arches); snmalloc was studied, two items adopted (PAL,
getpcstack new-arch frame walks) and two declined with ADRs (remote-free,
involution encoding -- they re-architect libumem). The allocator is now
hardware-validated beyond x86_64/aarch64:
- **UltraSPARC/illumos (host `sun`, v4.3.1):** builds as a real SPARCV9 object
  and `gmake check` is CLEAN -- 73 total, 50 PASS, 23 SKIP, 0 FAIL, 0 ERROR
  (stable across repeated runs and under heavy load).  The 2026-10-18 port
  fixed the 11 Linux-authored harnesses: 7 now PASS (portable RSS/VMA via
  /proc/self/{psinfo,map}; sigaction for illumos's one-shot signal(); grep -qE
  for non-GNU grep; gcc-when-no-cc; calloc-race realloc-move window closed;
  load-tolerant interval accounting) and 4 gdb-driven tests SKIP cleanly
  (illumos gdb 8.3.1 cannot attach via /proc; the native path is mdb's
  ::umem_* dcmds).  One real LIBRARY fix: the bundled issetugid() stub
  shadowed libc's, over-tainting every process (guarded with !HAVE_ISSETUGID).
  umem_test 1/2/3 PASS; interposer works.
- **RISC-V (host `lixr`, Spacemit X100, v4.3.0):** the lock-free rseq asm is
  WRITTEN, hardware-validated, and SHIPPED. The signal-storm SEGV was a wrong
  RSEQ signature (0x53053053 instead of RISC-V's 0xf1401073 = `csrw mhartid,
  x0`); glibc owns the rseq area and the kernel SIGSEGVs on an abort-signature
  mismatch. Fixed in v4.3.0, validated under the signal storm
  (repro_rseq_trailing_store + repro_reload_commit_abort PASS, umem_test 1/2/3
  PASS, rseq engages). `docs/results/r12/riscv-rseq-hardware.md`.

- Performance work is allowed. Every change still needs its before/after A/B
  (`hotpath_ab.sh`) with the fast path inside the null, or the cost recorded
  and justified. Soundness is not traded for a number (AGENTS.md 7).
- The README's honest framing stays: this was a hardening pass, not a security
  proof. It is `malloc`, so the surface is broad. Keep saying what has been
  shown and what has not.
- A privileged (setuid/root) or network-facing deployment is now defensible on
  the specific exposures the audits found, but that is not the same as proven
  safe against an unaudited class. Do not overstate it.

Owed, recorded honestly: the green CI/Pages badge (needs Codeberg Actions
enabled + a registered Forgejo runner -- a repo-settings step; the workflows
build green locally, docs/results/r11/task1-ci-pages-local-validation.md).
The x86 metal benchmark half of comparison-v3 is unrun: the arm half + both-arch
c1 are done and show no PAL/AAL drift from v2, and the x86 metal launch
intermittently hits the shared burner account's vCPU quota (other projects'
instances consume it; headroom comes and goes).  The illumos test-suite port is
DONE (v4.3.1, gmake check clean); the RISC-V lock-free rseq asm is DONE
(v4.3.0) -- neither is owed any more.

Open work is tracked in the round plans (`docs/plans/2026-09-28-round8.md`,
`docs/plans/2026-10-16-adopt-from-snmalloc.md`, and earlier), not here.
