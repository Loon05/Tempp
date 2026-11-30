#!/bin/bash
# Lap lai toan suite LinkTests (khong build lai): Debug xN roi Release xN. Dung: nohup bash build/run_repeat_v140.sh [N=5] > /dev/null 2>&1 &
# Ket qua: build/logs/repeat_<Cfg>_<i>.log va build/logs/repeat_summary.txt (dong cuoi "ALLDONE"). Dat 138/138 moi luot.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
N="${1:-5}"
LOGD="$ROOT/build/logs"; SUM="$LOGD/repeat_summary.txt"
mkdir -p "$LOGD"; : > "$SUM"
echo "START $(date '+%Y-%m-%d %H:%M:%S') N=$N" >> "$SUM"
ok=0; bad=0
for cfg in Debug Release; do
  for i in $(seq 1 "$N"); do
    ( cd "$ROOT/bin/Win32/$cfg" && timeout 600 ./LinkTests.exe ) > "$LOGD/repeat_${cfg}_${i}.log" 2>&1
    rc=$?
    tot=$(grep -E '^TOTAL' "$LOGD/repeat_${cfg}_${i}.log" | tail -n 1)
    echo "$cfg #$i exit=$rc $tot" >> "$SUM"
    if [ $rc -eq 0 ] && echo "$tot" | grep -q 'TOTAL 138  PASS 138  FAIL 0'; then ok=$((ok+1)); else bad=$((bad+1)); grep -E '^\[FAIL\]|^    FAIL|CRASHDIAG' "$LOGD/repeat_${cfg}_${i}.log" >> "$SUM"; fi
  done
done
echo "RESULT ok=$ok bad=$bad of $((2*N))" >> "$SUM"
echo "ALLDONE" >> "$SUM"
