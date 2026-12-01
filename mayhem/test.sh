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

# Runs upstream's QtTest suite (built by mayhem/build.sh into build/tests/bin) and
# sums the per-binary JUnit results. Benchmarks, the performance test and the
# timing-based file-watcher test are left out; from tst_log4qttest only
# RollingFileAppender_dateSuffix is skipped (it sleeps ~140 s waiting for date rolls).
BIN="$SRC/build/tests/bin"
TESTS=(tst_asyncappendertest tst_dailyrollingfileappendertest tst_headerfootertest
       tst_jsonlayouttest tst_jsontest tst_log4qttest tst_mainthreadappendertest
       tst_policytest tst_propertytest tst_writerappendertest tst_xmltest)
SLOW_FUNCS="RollingFileAppender_dateSuffix"
OUT="$(mktemp -d "${TMPDIR:-/tmp}/log4qt-tests.XXXXXX")"
passed=0 failed=0 skipped=0
for t in "${TESTS[@]}"; do
  if [ ! -x "$BIN/$t" ]; then
    echo "MISSING test binary $BIN/$t (mayhem/build.sh should have built it)" >&2
    failed=$((failed + 1)); continue
  fi
  args=()
  if [ "$t" = tst_log4qttest ]; then
    mapfile -t funcs < <("$BIN/$t" -functions 2>/dev/null | sed -n 's/()$//p' | grep -vxF "$SLOW_FUNCS")
    if [ "${#funcs[@]}" -eq 0 ]; then
      echo "$t listed no test functions" >&2; failed=$((failed + 1)); continue
    fi
    args=("${funcs[@]}")
  fi
  xml="$OUT/$t.xml"
  (cd "$OUT" && QT_QPA_PLATFORM=offscreen timeout 300 "$BIN/$t" "${args[@]}" -o "$xml,junitxml" -o -,txt) || true
  hdr="$(grep -o '<testsuite [^>]*>' "$xml" 2>/dev/null | head -1)"
  if [ -z "$hdr" ]; then
    echo "$t produced no JUnit report" >&2; failed=$((failed + 1)); continue
  fi
  attr() { echo "$hdr" | sed -n "s/.* $1=\"\([0-9]*\)\".*/\1/p"; }
  n=$(attr tests); f=$(attr failures); e=$(attr errors); s=$(attr skipped)
  n=${n:-0}; f=${f:-0}; e=${e:-0}; s=${s:-0}
  if [ "$n" -eq 0 ]; then
    echo "$t ran no tests" >&2; failed=$((failed + 1)); continue
  fi
  passed=$((passed + n - f - e - s)); failed=$((failed + f + e)); skipped=$((skipped + s))
  echo "== $t: tests=$n failures=$f errors=$e skipped=$s"
done
rm -rf "$OUT"
emit_ctrf "qttest" "$passed" "$failed" "$skipped"
