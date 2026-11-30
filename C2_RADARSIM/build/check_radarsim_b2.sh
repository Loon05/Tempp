#!/bin/bash
# check_radarsim_b2.sh - nghiem thu B2: khoi dong RadarSim voi radar.ini dinh dang moi,
# roi chay ProbeCenter de kiem tra giao tac PUR/CAT-062 (STREAMING -> TRACKS -> DEL -> RX062).
# Dung (Git Bash): bash build/check_radarsim_b2.sh > build/logs/b2_red.txt 2>&1
# Exit 0 chi khi ProbeCenter PASS.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RUNDIR="$ROOT/build/run/b2_r1"
PROBE="$ROOT/bin/Win32/Debug/ProbeCenter.exe"
LOGD="$ROOT/build/logs"

fail() { echo "RESULT FAIL $*"; echo "ALLDONE"; exit 1; }

# 1) RUNDIR moi
rm -rf "$RUNDIR"
mkdir -p "$RUNDIR" "$LOGD" || fail "mkdir RUNDIR"

# 2) Copy RadarSim.exe: uu tien bin/Win32/Debug, du tru la bin/Debug
if [ -f "$ROOT/bin/Win32/Debug/RadarSim.exe" ]; then
    cp "$ROOT/bin/Win32/Debug/RadarSim.exe" "$RUNDIR/"
elif [ -f "$ROOT/bin/Debug/RadarSim.exe" ]; then
    cp "$ROOT/bin/Debug/RadarSim.exe" "$RUNDIR/"
else
    fail "khong tim thay RadarSim.exe"
fi

# 3) radar.ini dinh dang MOI (+ [Net] ListenPort de exe CU van chay duoc)
cat > "$RUNDIR/radar.ini" <<'EOF'
[Radar]
SAC=1
SIC=11
BindIp=0.0.0.0
RequestPort=8000
AllowedUids=1,2,3,4
TimeScale=1
TrackUpdatePeriodSec=5
SeedTracks=4
CenterLat=21.0
CenterLon=105.0
BoundLatMin=21.0
BoundLatMax=21.0300
BoundLonMin=105.0
BoundLonMax=105.0005

[Net]
ListenPort=10000
EOF

# 4) Khoi dong RadarSim (nen), doi toi 10 s cho UDP :8000 len
cd "$RUNDIR" || fail "cd RUNDIR"
./RadarSim.exe &
PID=$!
PORT_UP=0
for i in $(seq 1 20); do
    if netstat -an -p UDP | grep -q ":8000 "; then PORT_UP=1; break; fi
    sleep 0.5
done
if [ "$PORT_UP" = "1" ]; then
    echo "RADAR_UP pid=$PID port8000=OK"
else
    echo "RADAR_UP pid=$PID port8000=KHONG_LEN (exe cu nghe 10000 - duong nhien theo giao thuc CAT-251)"
fi

# 5) Chay ProbeCenter
if [ -f "$PROBE" ]; then
    "$PROBE" --ip 127.0.0.1 --port 8000 --expect 4 --upd-min 8 --zero-timeout-ms 35000
    PROBE_CODE=$?
else
    echo "ProbeCenter.exe khong ton tai"
    PROBE_CODE=1
fi

# 6) Kill RadarSim bang moi truong hop
if kill -0 "$PID" 2>/dev/null; then
    kill -9 "$PID" 2>/dev/null
fi
PIDW=$(msys_tasklist=$(cmd //c tasklist //FO CSV 2>/dev/null | grep -i 'RadarSim.exe' | head -1 | sed 's/[^0-9]*\([0-9][0-9]*\).*/\1/'))
if [ -n "$PIDW" ]; then
    taskkill //PID "$PIDW" //F >/dev/null 2>&1
fi
sleep 1
if tasklist 2>/dev/null | grep -qi 'RadarSim.exe'; then
    echo "RADAR_KILL=THAT_BAI (van con tien trinh RadarSim.exe)"
else
    echo "RADAR_KILL=OK (khong con tien trinh RadarSim.exe)"
fi

if [ "$PROBE_CODE" = "0" ]; then
    echo "RESULT PASS RadarSim B2 ok"
    echo "ALLDONE"
    exit 0
else
    echo "RESULT FAIL ProbeCenter exit=$PROBE_CODE"
    echo "ALLDONE"
    exit 1
fi
