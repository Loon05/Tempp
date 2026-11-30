# b4_radars.ps1 - kich ban B4
. "$PSScriptRoot\b4_gui_lib.ps1"
try {
$pids=@()
$root="D:\ClaudeCode\C2_RADARSIM"
$build="$root\build"
$run="$build\run\b4"
$logs="$build\logs"
New-Item -ItemType Directory -Force -Path $logs | Out-Null
if(Test-Path $run){ Remove-Item $run -Recurse -Force }
foreach($d in "r1","r2","r3","c2"){ New-Item -ItemType Directory -Force -Path "$run\$d" | Out-Null }

$rel="$root\bin\Win32\Release"
$dbg="$root\bin\Win32\Debug"
$radarExe="RadarSim.exe"; $c2Exe="C2Center.exe"
$srcExe=if(Test-Path "$rel\$radarExe"){$rel}else{$dbg}
$srcC2=if(Test-Path "$rel\$c2Exe"){$rel}else{$dbg}
Copy-Item "$srcExe\$radarExe" "$run\r1\" -Force
Copy-Item "$srcExe\$radarExe" "$run\r2\" -Force
Copy-Item "$srcExe\$radarExe" "$run\r3\" -Force
Copy-Item "$srcC2\$c2Exe" "$run\c2\" -Force

# radar.ini
function WriteRadarIni($dir,$sic,$port,$lat,$lon,$seed,$offset,$bounds){
  $b=""
  if($bounds){ $b=@"
BoundLatMin=$($lat-0.0005)
BoundLatMax=$($lat+0.0005)
BoundLonMin=$($lon-0.0005)
BoundLonMax=$($lon+0.0005)
"@ }
  @"
[Radar]
SAC=1
SIC=$sic
Name=Radar-$sic
BindIp=0.0.0.0
RequestPort=$port
AllowedUids=1,2,3,4
TimeScale=20
TrackUpdatePeriodSec=5
ClockOffsetSec=$offset
SeedTracks=$seed
CenterLat=$lat
CenterLon=$lon
RangeKm=0
$b
"@ | Set-Content -Path "$dir\radar.ini" -Encoding ASCII
}
WriteRadarIni "$run\r1" 11 8000 21.03 105.85 3 0 $false
WriteRadarIni "$run\r2" 12 8100 20.90 106.10 3 5 $false
WriteRadarIni "$run\r3" 13 8200 21.20 105.60 3 -3 $true

# c2center.ini
@"
[Center]
Uid=2
BindIp=0.0.0.0
TimeScale=20

[Radar1]
Ip=127.0.0.1
Port=8000
Enabled=1

[Radar2]
Ip=127.0.0.1
Port=8100
Enabled=1

[Radar3]
Ip=127.0.0.1
Port=8200
Enabled=1

[View]
CenterLat=21.05
CenterLon=105.8
RangeKm=0
"@ | Set-Content -Path "$run\c2\c2center.ini" -Encoding ASCII

$failReason=""
function Fail($r){ $script:failReason=$r; throw "FAIL: $r" }

# start radars
$pids=@()
foreach($d in "r1","r2","r3"){
  $p=Start-Process -FilePath "$run\$d\RadarSim.exe" -WorkingDirectory "$run\$d" -PassThru
  $pids+=$p.Id
}
Start-Sleep -Seconds 2
foreach($port in 8000,8100,8200){
  if(-not (netstat -an -p UDP | Select-String ":$port\s")){ Fail "port $port not listening" }
}
$c2p=Start-Process -FilePath "$run\c2\C2Center.exe" -WorkingDirectory "$run\c2" -PassThru
$pids+=$c2p.Id
Start-Sleep -Seconds 20

# read status
$statusPath="$run\c2\c2center_status.txt"
if(-not (Test-Path $statusPath)){ Fail "status file missing" }
$st=Get-Content $statusPath
# parse lines link= and tracks
$links=@{}
foreach($line in $st){
  if($line -match '^link=(\d+)\s+.*?\bstate=(\d+)\s+.*?\btracks=(\d+)\s+.*?\boffsetMs=(-?\d+)\s+.*?\brttMs=(\d+)\s+.*?\bq=(\d+)'){
    $links[$matches[1]]=@{state=[int]$matches[2];tracks=[int]$matches[3];offset=[int]$matches[4];rtt=[int]$matches[5];q=[int]$matches[6]}
  }
}
Write-Host "STATUS:"
$st | ForEach-Object { Write-Host $_ }
foreach($i in 1,2,3){
  if(-not $links.ContainsKey("$i")){ Fail "missing link $i" }
  if($links["$i"].state -ne 3){ Fail "link $i state=$($links["$i"].state) (not 3 STREAMING)" }
}
$total=($links.Values | ForEach-Object {$_.tracks}) | Measure-Object -Sum | Select-Object -ExpandProperty Sum
if($total -lt 6){ Fail "total tracks=$total <6" }
if($links["1"].offset -lt -500 -or $links["1"].offset -gt 500){ Fail "r1 offset=$($links["1"].offset)" }
if($links["2"].offset -lt 4500 -or $links["2"].offset -gt 5500){ Fail "r2 offset=$($links["2"].offset)" }
if($links["3"].offset -lt -3500 -or $links["3"].offset -gt -2500){ Fail "r3 offset=$($links["3"].offset)" }
foreach($i in 1,2,3){ if($links["$i"].q -ne 2){ Fail "link $i q=$($links["$i"].q)" } }

SaveWindowPng "C2Center" "$logs\b4_c2center.png" | Out-Null

# toggle off
SendCommand "C2Center" 1014 | Out-Null
Start-Sleep -Seconds 6
$st2=Get-Content $statusPath
# reparse minimal: check link1 state=0 tracks=0
$links2=@{}
foreach($line in $st2){
  if($line -match '^link=(\d+)\s+.*?\bstate=(\d+)\s+.*?\btracks=(\d+)'){
    $links2[$matches[1]]=@{state=[int]$matches[2];tracks=[int]$matches[3]}
  }
}
if($links2["1"].state -ne 0){ Fail "toggle off: link1 state=$($links2["1"].state)" }
if($links2["1"].tracks -ne 0){ Fail "toggle off: link1 tracks=$($links2["1"].tracks)" }
foreach($i in 2,3){ if($links2["$i"].state -ne 3){ Fail "toggle off: link $i state=$($links2["$i"].state)" } }
SaveWindowPng "C2Center" "$logs\b4_toggle_off.png" | Out-Null

# toggle on
SendCommand "C2Center" 1014 | Out-Null
Start-Sleep -Seconds 8
$st3=Get-Content $statusPath
$links3=@{}
foreach($line in $st3){
  if($line -match '^link=(\d+)\s+.*?\bstate=(\d+)'){
    $links3[$matches[1]]=@{state=[int]$matches[2]}
  }
}
if($links3["1"].state -ne 3){ Fail "toggle on: link1 state=$($links3["1"].state)" }

# kill r2, change offset -3, restart
$r2pid=GetProcIdByExe "$run\r2\RadarSim.exe"
if($r2pid -gt 0){ Stop-Process -Id $r2pid -Force; WaitPidGone $r2pid 5000 | Out-Null }
# edit ini
(Get-Content "$run\r2\radar.ini") -replace "ClockOffsetSec=5","ClockOffsetSec=-3" | Set-Content "$run\r2\radar.ini" -Encoding ASCII
$p=Start-Process -FilePath "$run\r2\RadarSim.exe" -WorkingDirectory "$run\r2" -PassThru
$pids+=$p.Id
Start-Sleep -Seconds 15
$st4=Get-Content $statusPath
$links4=@{}
foreach($line in $st4){
  if($line -match '^link=2\s+.*?\boffsetMs=(-?\d+)'){
    $links4["2"]=[int]$matches[1]
  }
}
if($links4["2"] -lt -3500 -or $links4["2"] -gt -2500){ Fail "r2 new offset=$($links4["2"])" }

# close C2Center via WM_CLOSE
$closeStart=[Diagnostics.Stopwatch]::StartNew()
$h=FindWindowLike "C2Center"
[B4Win]::PostMessage($h,[B4Win]::WM_CLOSE,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
$gone=WaitPidGone $c2p.Id 8000
$closeStart.Stop()
if(-not $gone){ Fail "C2Center not exited within 8s" }

# kill all
foreach($procId in $pids){ try { Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue } catch {} }
Write-Host "RESULT PASS"
Write-Host "ALLDONE"
exit 0
} catch {
  Write-Host "RESULT FAIL $($_.Exception.Message)"
  Write-Host "ALLDONE"
  exit 1
} finally {
  foreach($procId in $pids){ try { Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue } catch {} }
}
