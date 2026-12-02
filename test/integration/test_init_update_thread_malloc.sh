#!/usr/bin/env bash
#
# The update thread allocating while umem_init() is still running must not
# deadlock the process (see test/integration/repro_init_update_thread_malloc.c
# for the defect and how the program forces it).
#
# Runs repro_init_update_thread_malloc under LD_PRELOAD=libumem_malloc.so
# UMEM_INIT_HELPER_RUNS times (default 3).  The program has its own 20 s
# SIGALRM; this driver also SIGKILLs any run still alive after 40 s, because a
# deadlocked process can ignore SIGTERM (FreeBSD's timeout(1) sends it and
# left a hung run alive for days).
#
# Exit: 0 pass, 1 the defect reproduces, 77 prerequisite missing, 99 harness.
set -u

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
if [[ $(uname -s) == Darwin ]]; then
	echo "SKIP: no LD_PRELOAD drop-in on macOS: an inserted libumem_malloc.dylib"
	echo "      does not rebind the program's malloc (two-level namespace)"
	exit 77
fi
PRELOAD=""
for c in "$ROOT"/.libs/libumem_malloc.so "$ROOT"/.libs/libumem_malloc.so.*; do
	[[ -f $c ]] && { PRELOAD=$c; break; }
done
[[ -n $PRELOAD ]] || { echo "SKIP: libumem_malloc.so not built"; exit 77; }
BIN="$ROOT/test/integration/repro_init_update_thread_malloc"
[[ -x $BIN ]] || { echo "SKIP: repro_init_update_thread_malloc not built"; exit 77; }

OUT=$(mktemp) || exit 99
trap 'rm -f "$OUT"' EXIT
RUNS=${UMEM_INIT_HELPER_RUNS:-3}
fail=0; skip=0
for ((i = 0; i < RUNS; i++)); do
	# illumos runs 64-bit programs with LD_PRELOAD_64; set both.
	LD_PRELOAD="$PRELOAD" LD_PRELOAD_64="$PRELOAD" "$BIN" >"$OUT" 2>&1 &
	pid=$!
	rc=124
	for ((t = 0; t < 400; t++)); do
		if ! kill -0 "$pid" 2>/dev/null; then wait "$pid"; rc=$?; break; fi
		sleep 0.1
	done
	if [[ $rc -eq 124 ]]; then
		kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
		echo "  run $i: still running after 40 s, killed"
		fail=1; continue
	fi
	echo "  run $i: rc=$rc $(head -1 "$OUT")"
	case $rc in
	0) ;;
	77) skip=1 ;;
	1) fail=1 ;;
	*) echo "HARNESS: unexpected exit $rc"; exit 99 ;;
	esac
done
if (( fail )); then
	echo "RESULT: FAIL (umem_init() deadlocked against its own update thread)"
	exit 1
fi
if (( skip )); then echo "RESULT: SKIP"; exit 77; fi
echo "RESULT: PASS"
exit 0
