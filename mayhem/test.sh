#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Upstream's C++ unit tests (tests/test_*.cpp, built by mayhem/build.sh into build-tests/tests).
# Each binary prints "Running test <name>" before each case and assert()s the expected values
# (tests/utils.h #undefs NDEBUG); a failed assertion aborts the binary. A case counts as passed only
# when its binary printed it and then exited 0, so a binary that prints nothing (no-op) fails.
# The tests load tests/sample_data relative to tests/, like upstream's ctest WORKING_DIRECTORY.
BIN="$SRC/build-tests/tests"
TESTS=(test_opentime test_bundle test_clip test_composition test_editAlgorithm test_serialization
       test_serializableCollection test_stack_algo test_timeline test_track)
passed=0 failed=0
for t in "${TESTS[@]}"; do
  if [ ! -x "$BIN/$t" ]; then
    echo "missing $BIN/$t: mayhem/build.sh did not build the test suite" >&2
    failed=$((failed + 1)); continue
  fi
  out=$(cd "$SRC/tests" && TMPDIR="${TMPDIR:-/tmp}" "$BIN/$t" 2>&1); rc=$?
  n=$(printf '%s\n' "$out" | grep -c '^Running test ' || true)
  if [ "$rc" -eq 0 ] && [ "$n" -gt 0 ]; then
    passed=$((passed + n)); echo "PASS $t ($n cases)"
  else
    printf '%s\n' "$out" | tail -5
    echo "FAIL $t (exit $rc, $n cases started)"
    [ "$n" -gt 0 ] && passed=$((passed + n - 1))
    failed=$((failed + 1))
  fi
done
emit_ctrf "otio-cxx-tests" "$passed" "$failed" 0
