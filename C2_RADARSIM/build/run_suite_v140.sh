#!/bin/bash
# Chay chuoi nghiem thu tren v140 (VS2015): rebuild Debug (log chi tiet), LinkTests Debug x2 + AsterixTests Debug,
# LinkTests Release x1 + AsterixTests Release (Release da build san: dat REBUILD_RELEASE=1 de build lai).
# Ket qua: build/logs/suite_*.log va build/logs/suite_summary.txt (dong cuoi "ALLDONE" hoac "FAIL ...").
# Dung (Git Bash):  nohup bash build/run_suite_v140.sh > /dev/null 2>&1 &
# MSBuild co the doi bang bien MSBUILD (mac dinh VS2019 BuildTools tren may nay).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MSB="${MSBUILD:-/d/VSS/VSS2019/MSBuild/Current/Bin/MSBuild.exe}"
LOGD="$ROOT/build/logs"
SUM="$LOGD/suite_summary.txt"
mkdir -p "$LOGD"
cd "$ROOT" || exit 1
: > "$SUM"
note() { echo "$*" | tee -a "$SUM"; }
fail() { note "FAIL $*"; exit 1; }
t0=$(date +%s)

note "START $(date '+%Y-%m-%d %H:%M:%S')"
"$MSB" C2_RADARSIM.sln -t:Rebuild -p:Configuration=Debug -p:Platform=Win32 -m -nologo -v:d > "$LOGD/sln_debug_v140.log" 2>&1 \
    || fail "build Debug (xem sln_debug_v140.log)"
note "BUILD Debug OK: $(grep -E '^ +[0-9]+ (Warning|Error)\(s\)' "$LOGD/sln_debug_v140.log" | tr -s ' ' | tr '\n' ' ') cl=$(grep -c 'Visual Studio 14.0.VC.bin.CL.exe' "$LOGD/sln_debug_v140.log") lan; D9030=$(grep -c D9030 "$LOGD/sln_debug_v140.log")"

if [ "${REBUILD_RELEASE:-0}" = "1" ]; then
    "$MSB" C2_RADARSIM.sln -t:Rebuild -p:Configuration=Release -p:Platform=Win32 -m -nologo -v:d > "$LOGD/sln_release_v140.log" 2>&1 \
        || fail "build Release (xem sln_release_v140.log)"
fi
note "BUILD Release: $(grep -E '^ +[0-9]+ (Warning|Error)\(s\)' "$LOGD/sln_release_v140.log" | tr -s ' ' | tr '\n' ' ')"

run() {   # run <ten> <config> <exe>
    local name="$1" cfg="$2" exe="$3"
    ( cd "$ROOT/bin/Win32/$cfg" && timeout 600 "./$exe" ) > "$LOGD/suite_${name}.log" 2>&1
    local rc=$?
    note "RUN $name (exit $rc): $(grep -E 'TOTAL' "$LOGD/suite_${name}.log" | tail -n 1)"
    grep -E '^\[FAIL\]|^    FAIL' "$LOGD/suite_${name}.log" >> "$SUM"
}
run linktests_debug_1   Debug   LinkTests.exe
run linktests_debug_2   Debug   LinkTests.exe
run asterixtests_debug  Debug   AsterixTests.exe
run linktests_release_1 Release LinkTests.exe
run asterixtests_release Release AsterixTests.exe

note "ELAPSED $(( $(date +%s) - t0 )) s"
note "ALLDONE"
