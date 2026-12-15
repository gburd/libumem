#!/usr/bin/env bash
#
# End-to-end test for the umem inspection toolchain.
#
# Verifies:
#   1. UMEM_DEBUG=audit captures non-zero stack depth (ie getpcstack works)
#   2. umem --pid attaches and runs findleaks
#   3. JSON output is well-formed and accurate
#   4. Live findleaks matches expected leak count from the test program
#   5. Magazine cached-set subtraction works
#   6. Binary snapshot round-trips through the offline reader
#   7. log dump returns audit records with stacks
#   8. whatis resolves an arbitrary leaked address
set -euo pipefail

cd "$(dirname "$0")/../.."
ROOT=$(pwd)
TOOL=$ROOT/tools/umem

if [[ ! -x $TOOL ]]; then
	echo "FAIL: $TOOL not found / not executable"
	exit 1
fi
# The umem tool drives live --pid inspection through gdb.  Where gdb is
# present but cannot attach (illumos gdb 8.3.1 dumps core attaching via
# /proc), every --pid assertion here would spuriously FAIL.  Probe once and
# SKIP -- the illumos-native live path is mdb's ::umem_* dcmds, tested apart.
if command -v gdb >/dev/null 2>&1; then
	sleep 20 & _sp_probe=$!
	# set -e is active: capture gdb's status without letting a nonzero (or a
	# core-dump) abort the script before we can turn it into a clean SKIP.
	_gdb_probe=$(timeout 20 gdb -nx -batch -p "$_sp_probe" -ex detach -ex quit 2>&1) && _gdb_rc=0 || _gdb_rc=$?
	kill "$_sp_probe" 2>/dev/null || true
	wait "$_sp_probe" 2>/dev/null || true
	# gdb exits 0 when the attach itself fails (Yama ptrace_scope=1 on
	# GitHub's Ubuntu runners prints "ptrace: Inappropriate ioctl for
	# device"), so the text decides; same list as tool_common.sh's.
	if [[ $_gdb_rc -ne 0 ]] || printf '%s' "$_gdb_probe" | grep -qiE 'dumped core|Value too large|cannot attach|ptrace|Operation not permitted'; then
		echo "SKIP: gdb present but cannot attach on this platform (umem --pid needs it)"
		printf '%s\n' "$_gdb_probe" | sed 's/^/  gdb: /' | head -3
		exit 77
	fi
else
	echo "SKIP: gdb not installed (umem --pid needs it)"; exit 77
fi
# The JSON assertions below are written in python3.  Skip rather than fail
# when it is absent: a sandboxed or minimal build environment legitimately
# has no python3, and the allocator is not what is under test here. 77 is
# automake's SKIP status (exit 0 would report a false PASS).
if ! command -v python3 >/dev/null 2>&1; then
	echo "SKIP: python3 not installed (JSON assertions need it)"
	exit 77
fi

if [[ ! -x $ROOT/test/test_inspect_live ]]; then
	echo "FAIL: $ROOT/test/test_inspect_live not built (run make)"
	exit 1
fi

PIDFILE=$(mktemp)
# mktemp --suffix is GNU-only (absent on illumos/BSD).  Use a portable
# template and append the .ums suffix ourselves (SNAPFILE is a -u name the
# snapshot writer creates, so we only need a unique path).
SNAPFILE=$(mktemp -u)${SNAPFILE_SFX:-.ums}
LOGFILE=$(mktemp)

cleanup() {
	if [[ -n ${TPID:-} ]]; then
		kill -9 "$TPID" 2>/dev/null || true
	fi
	if [[ -n ${SH_PID:-} ]]; then
		kill -9 "$SH_PID" 2>/dev/null || true
	fi
	rm -f "$PIDFILE" "$SNAPFILE" "$LOGFILE"
	wait 2>/dev/null || true
}
trap cleanup EXIT

UMEM_DEBUG=audit UMEM_LOGGING=transaction=1m \
    LD_LIBRARY_PATH="$ROOT/.libs" \
    "$ROOT/test/test_inspect_live" "$PIDFILE" >/dev/null &
SH_PID=$!

# Wait for the test program to register its pid.
for _ in $(seq 1 30); do
	[ -s "$PIDFILE" ] && break
	sleep 0.1
done
if [[ ! -s $PIDFILE ]]; then
	echo "FAIL: test_inspect_live did not write its pid to $PIDFILE"
	exit 1
fi
TPID=$(cat "$PIDFILE")
echo "test pid: $TPID"

# Wait for libumem to finish initialising in the target.
sleep 0.3

# ---------------------------------------------------------------------------
# Test 1: live findleaks (text)
# ---------------------------------------------------------------------------
echo "[1/8] live findleaks --text"
"$TOOL" --pid "$TPID" findleaks -n 20 >"$LOGFILE" 2>&1 || {
	cat "$LOGFILE"
	echo "FAIL: findleaks returned non-zero"
	exit 1
}
grep -q "^findleaks: " "$LOGFILE" || {
	cat "$LOGFILE"
	echo "FAIL: findleaks output missing summary line"
	exit 1
}

# ---------------------------------------------------------------------------
# Test 2: live findleaks (json) -- accurate counts
# ---------------------------------------------------------------------------
echo "[2/8] live findleaks --json (parse + assert counts)"
JSON=$("$TOOL" --pid "$TPID" findleaks -f json)
python3 - "$JSON" <<'PY'
import json, sys
d = json.loads(sys.argv[1])
# test program leaks: 2 x 4096-byte allocs from leak_big()
#                    + 10 x 64-byte allocs from leak_small() called twice
# = 12 buffers, 8832 bytes total.
assert d["total_buffers"] == 12, f"expected 12 leaked buffers, got {d['total_buffers']}"
assert d["total_bytes"] == 8832, f"expected 8832 bytes leaked, got {d['total_bytes']}"
# Cached buffers from the churn loop sitting in magazines.
#
# This is deliberately a RANGE, not an equality.  `cached_skipped` counts
# churn-loop buffers that are free but still resident in a magazine, which
# depends on how rounds happen to be distributed between the loaded and
# previous magazines, whether the update thread flushed in between, and
# whether the rseq fast path is compiled in.  It is not a property of the
# allocator being correct.
#
# The old `== 2` assertion made this test fail ~17% of runs in a default
# build and 12/12 under --disable-rseq (measured: see
# docs/results/2026-09-21-make-check-flaky-inspect-e2e.log), producing false
# reds that agents then mis-attributed to their own changes.  What this test
# must actually establish is that the cached-set subtraction RUNS and does
# not over-subtract: the deliberate leaks below are the deterministic part.
#
# Phase 3 re-measured this after the accounting fix (rseq magazines are now
# subtracted too).  It is STILL NOT DETERMINISTIC: 12 runs of a default build
# gave 2,1,2,2,2,2,2,1,1,2,2,2 and 12 runs of --disable-rseq gave 1 every
# time.  So the bound is tightened from 32 to 8 -- enough to catch
# over-subtraction, without asserting a value the allocator does not promise.
# It is deliberately not asserted >= 1: with PTC enabled a freed buffer can
# land in a thread-local bin instead of a magazine, and nothing guarantees any
# given run leaves one in a magazine.
assert 0 <= d["cached_skipped"] <= 8, \
    f"cached_skipped out of plausible range: {d['cached_skipped']}"
# At least one class with cache=umem_alloc_4096
assert any(c["cache"] == "umem_alloc_4096" for c in d["classes"]), \
    "no umem_alloc_4096 leak class found"
assert any(c["cache"] == "umem_alloc_64"   for c in d["classes"]), \
    "no umem_alloc_64 leak class found"
# Stacks should be non-empty (UMEM_DEBUG=audit + getpcstack working)
for c in d["classes"]:
    assert len(c["stack"]) > 0, f"empty stack for class {c}"
print(f"  OK: {d['total_buffers']} buffers, {d['total_bytes']} bytes, "
      f"{d['cached_skipped']} cached, {len(d['classes'])} classes")
PY

# ---------------------------------------------------------------------------
# Test 3: status
# ---------------------------------------------------------------------------
echo "[3/8] live status --json"
"$TOOL" --pid "$TPID" status -f json | python3 -c '
import json, sys
d = json.loads(sys.stdin.read())
caches = d["caches"]
assert len(caches) > 30, f"expected many caches, got {len(caches)}"
named = {c["name"] for c in caches}
assert "umem_alloc_4096" in named
assert "umem_alloc_64"   in named
print(f"  OK: {len(caches)} caches reported")
'

# ---------------------------------------------------------------------------
# Test 4: log dump returns records with non-zero stacks
# ---------------------------------------------------------------------------
echo "[4/8] live log dump"
"$TOOL" --pid "$TPID" log -f json -n 50 | python3 -c '
import json, sys
d = json.loads(sys.stdin.read())
n = len(d["records"])
assert n > 0, "transaction log empty"
with_stack = sum(1 for r in d["records"] if len(r["stack"]) > 0)
assert with_stack >= n // 2, \
    f"too few records with stacks ({with_stack}/{n}) -- getpcstack broken?"
print(f"  OK: {n} records, {with_stack} with stack traces")
'

# ---------------------------------------------------------------------------
# Test 5: walk allocated -- enumerate buffers
# ---------------------------------------------------------------------------
echo "[5/8] live walk allocated"
# -n 0 = no truncation.  This used to be -n 200 and passed only because the
# whole heap fit in 200 entries.  The walk lists caches in creation order,
# internal metadata caches first, so a truncated walk of ANY real process
# shows umem_bufctl_cache entries and nothing of the user's.  The 4 MiB qcache
# slab floor (UMEM_MIN_QCACHE_SLAB) pre-creates ~1100 bufctls at startup and
# turned that latent assumption into a red.  What this step must establish is
# that the walk enumerates live buffers and includes the user's allocation,
# so walk everything.
"$TOOL" --pid "$TPID" walk allocated -f json -n 0 | python3 -c '
import json, sys
d = json.loads(sys.stdin.read())
assert len(d["entries"]) > 0
sizes = {e["size"] for e in d["entries"]}
assert 4096 in sizes, "4096-byte alloc not seen in walk output"
print("  OK:", len(d["entries"]), "buffers walked")
'

# ---------------------------------------------------------------------------
# Test 6: whatis on a leaked address
# ---------------------------------------------------------------------------
echo "[6/8] live whatis"
ADDR=$("$TOOL" --pid "$TPID" findleaks -f json | python3 -c '
import json, sys
d = json.loads(sys.stdin.read())
for c in d["classes"]:
    if c["cache"] == "umem_alloc_4096":
        print(c["sample"])
        break
')
if [[ -z $ADDR ]]; then
	echo "FAIL: no umem_alloc_4096 sample address found"
	exit 1
fi
"$TOOL" --pid "$TPID" whatis "$ADDR" >"$LOGFILE"
grep -q "umem_alloc_4096" "$LOGFILE" || {
	cat "$LOGFILE"
	echo "FAIL: whatis did not identify umem_alloc_4096"
	exit 1
}
grep -q "ALLOCATED" "$LOGFILE" || {
	cat "$LOGFILE"
	echo "FAIL: whatis did not report ALLOCATED state"
	exit 1
}
echo "  OK: whatis($ADDR) -> umem_alloc_4096 ALLOCATED"

# ---------------------------------------------------------------------------
# Test 7: snapshot binary write + offline read consistency
# ---------------------------------------------------------------------------
echo "[7/8] snapshot binary round-trip"
"$TOOL" --pid "$TPID" snapshot "$SNAPFILE" >/dev/null
[[ -s $SNAPFILE ]] || { echo "FAIL: empty snapshot file"; exit 1; }

# Verify magic
MAGIC=$(head -c 4 "$SNAPFILE")
[[ $MAGIC == "UMS2" ]] || { echo "FAIL: wrong magic ($MAGIC)"; exit 1; }

# Offline must match live counts.
"$TOOL" --dump "$SNAPFILE" findleaks -f json | python3 -c '
import json, sys
d = json.loads(sys.stdin.read())
assert d["total_buffers"] == 12, "offline buffer count mismatch"
assert d["total_bytes"] == 8832, "offline byte count mismatch"
assert 0 <= d["cached_skipped"] <= 8, \
    f"offline cached_skipped out of plausible range: {d['cached_skipped']}"
print("  OK: offline matches live")
'

# ---------------------------------------------------------------------------
# Test 8: snapshot status / log readability
# ---------------------------------------------------------------------------
echo "[8/8] snapshot status + log readable offline"
"$TOOL" --dump "$SNAPFILE" status -f json | python3 -c '
import json, sys
d = json.loads(sys.stdin.read())
assert len(d["caches"]) > 30
print("  OK:", len(d["caches"]), "caches")
'

echo ""
echo "ALL 8 TESTS PASSED"
