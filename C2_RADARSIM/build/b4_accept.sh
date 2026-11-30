#!/usr/bin/env bash
set -u
ROOT="D:/ClaudeCode/C2_RADARSIM"
LOGS="$ROOT/build/logs"
mkdir -p "$LOGS"
SUMMARY="$LOGS/b4_summary.txt"
: > "$SUMMARY"
MSBUILD="${MSBUILD:-/d/VSS/VSS2019/MSBuild/Current/Bin/MSBuild.exe}"
[ -x "$MSBUILD" ] || fail "khong thay MSBuild"
PS=/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
[ -x "$PS" ] || fail "khong thay powershell"
SLN="$ROOT/C2_RADARSIM.sln"
fail(){ echo "FAIL: $1" | tee -a "$SUMMARY"; exit 1; }

# build debug + release
for cfg in Debug Release; do
  "$MSBUILD" "$SLN" -t:Rebuild -p:Configuration=$cfg -p:Platform=Win32 -m -nologo -v:m > "$LOGS/b4_build_${cfg,,}.log" 2>&1 || fail "build $cfg"
  echo "BUILD $cfg: $(grep -E 'Warning\(s\)|Error\(s\)' "$LOGS/b4_build_${cfg,,}.log" | tail -1)" | tee -a "$SUMMARY"
done

# LinkTests
for cfg in Debug Release; do
  "$ROOT/bin/Win32/$cfg/LinkTests.exe" > "$LOGS/b4_linktests_${cfg,,}.txt" 2>&1 || fail "LinkTests $cfg"
done
# AsterixTests
for cfg in Debug Release; do
  "$ROOT/bin/Win32/$cfg/AsterixTests.exe" > "$LOGS/b4_asterix_${cfg,,}.txt" 2>&1 || fail "AsterixTests $cfg"
done

# dumpbin dependents
DUMPBIN=$(ls D:/VSS/VSS2019/VC/Tools/MSVC/*/bin/Hostx64/x86/dumpbin.exe 2>/dev/null | head -1)
if [ -z "$DUMPBIN" ]; then DUMPBIN=$(ls D:/VSS/VSS2019/VC/Tools/MSVC/*/bin/Hostx86/x86/dumpbin.exe 2>/dev/null | head -1); fi
[ -x "$DUMPBIN" ] || fail "khong thay dumpbin"
for exe in RadarSim.exe C2Center.exe LinkTests.exe; do
  [ -f "$ROOT/bin/Win32/Release/$exe" ] || fail "thieu $exe"
  out=$(MSYS_NO_PATHCONV=1 "$DUMPBIN" /dependents "$ROOT/bin/Win32/Release/$exe" 2>&1)
  if echo "$out" | grep -E "MSVCP140|VCRUNTIME140|MFC140" >/dev/null; then
    echo "$out" >> "$LOGS/b4_dumpbin.txt"; fail "redist dep in $exe"
  fi
done

# run radars script
"$PS" -NoProfile -ExecutionPolicy Bypass -File "$ROOT/build/b4_radars.ps1" > "$LOGS/b4_radars.txt" 2>&1
rc=$?
cat "$LOGS/b4_radars.txt" >> "$SUMMARY"
if [ $rc -ne 0 ]; then fail "b4_radars.ps1 rc=$rc"; fi
if ! grep -q "ALLDONE" "$LOGS/b4_radars.txt"; then fail "no ALLDONE"; fi
echo "ALLDONE" >> "$SUMMARY"
exit 0