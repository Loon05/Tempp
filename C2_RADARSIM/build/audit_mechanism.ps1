# audit_mechanism.ps1 - kiem co che van hanh that RadarSim/C2Center (khong sua code production)
# Log: build\logs\audit_report.txt ; anh chup: build\logs\audit_shot_*.png
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'b4_gui_lib.ps1')

$root  = "D:\\ClaudeCode\\C2_RADARSIM"
$run   = "$root\\build\\run\\audit"
$logs  = "$root\\build\\logs"
$report= "$logs\\audit_report.txt"
New-Item -ItemType Directory -Force -Path $logs, $run | Out-Null
Set-Content -Path $report -Value ("=== audit_mechanism " + (Get-Date -Format s) + " ===") -Encoding UTF8
$script:res = @{}
$script:metric = @{}
$script:pids = @()
$script:failAny = $false
$script:anomaly = @()

function Log($m){ $m | Add-Content $report; Write-Host $m }
function Pass($n,$d){ Log ("PASS  {0}  |  {1}" -f $n,$d); $script:res[$n]="PASS $d" }
function Fail($n,$d){ Log ("FAIL  {0}  |  {1}" -f $n,$d); $script:res[$n]="FAIL $d"; $script:failAny=$true; ShotAll ("fail_" + $n) }
function Anomaly($d){ Log ("ANOMALY  " + $d); $script:anomaly += $d }

if(-not ("AuditWin" -as [type])){
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public class AuditWin {
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, System.Text.StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, System.Text.StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", EntryPoint="SendMessageW")] public static extern IntPtr SendMessageInt(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", EntryPoint="SendMessageW")] public static extern IntPtr SendMessageLvi(IntPtr h, uint m, int w, ref LVITEM i);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  public struct LVITEM { public uint mask; public int iItem; public int iSubItem; public uint state; public uint stateMask; public IntPtr pszText; public int cchTextMax; public int iImage; public IntPtr lParam; }
  public const uint LVM_GETITEMCOUNT = 0x1004;
  public const uint LVM_SETITEMSTATE = 0x102B;
  public const uint BM_CLICK = 0x00F5;
}
"@
}

function Get-WindowsOfPid([uint32]$procId){
  $script:acc = @{}
  $cb = [AuditWin+EnumProc]{ param($h,$l)
    $p=[uint32]0; [AuditWin]::GetWindowThreadProcessId($h,[ref]$p) | Out-Null
    if($p -eq $procId){
      $sb=New-Object System.Text.StringBuilder 256
      [AuditWin]::GetWindowTextW($h,$sb,256)|Out-Null
      $script:acc[$h]=$sb.ToString()
    }
    return $true }
  [AuditWin]::EnumWindows($cb,[IntPtr]::Zero)|Out-Null
  return $script:acc
}
function Get-MainHwnd([uint32]$procId,$sub){
  foreach($kv in (Get-WindowsOfPid $procId).GetEnumerator()){
    if($kv.Value -like ("*" + $sub + "*")){ return $kv.Key }
  }
  return [IntPtr]::Zero
}
function Get-ListCount($mainHwnd,[int]$ctrlId){
  $c=[AuditWin]::GetDlgItem($mainHwnd,$ctrlId)
  if($c -eq [IntPtr]::Zero){ return -1 }
  return [int][AuditWin]::SendMessageInt($c,[AuditWin]::LVM_GETITEMCOUNT,[IntPtr]::Zero,[IntPtr]::Zero)
}
# CHON item 0 bang click gia lap (WM_LBUTTONDOWN/UP) - KHONG dung LVM_SETITEMSTATE
# (SendMessage LVITEM 64-bit sang control 32-bit lam crash process target - da xac nhan 2 lan)
function Select-ListItem0($mainHwnd,[int]$ctrlId){
  $c=[AuditWin]::GetDlgItem($mainHwnd,$ctrlId)
  if($c -eq [IntPtr]::Zero){ return $false }
  $hdr=[AuditWin]::SendMessageInt($c,0x1065,[IntPtr]::Zero,[IntPtr]::Zero)  # LVM_GETHEADER
  $hh=0
  if($hdr -ne [IntPtr]::Zero){
    $r=New-Object B4Win+RECT
    [B4Win]::GetWindowRect($hdr,[ref]$r)|Out-Null
    $hh=$r.Bottom-$r.Top
  }
  $sp=[int][AuditWin]::SendMessageInt($c,0x100A,[IntPtr]::Zero,[IntPtr]::Zero)  # LVM_GETITEMSPACING
  $ih=(($sp -shr 16) -band 0xFFFF)
  if($ih -le 0){ $ih=18 }
  $x=10
  $y=$hh + [int]($ih/2)
  $lp=[IntPtr]((($y -shl 16) -bor ($x -band 0xFFFF)))
  [AuditWin]::PostMessage($c,0x0201,[IntPtr]1,$lp)|Out-Null  # WM_LBUTTONDOWN MK_LBUTTON
  Start-Sleep -Milliseconds 80
  [AuditWin]::PostMessage($c,0x0202,[IntPtr]0,$lp)|Out-Null  # WM_LBUTTONUP
  Start-Sleep -Milliseconds 80
  $st=[long][AuditWin]::SendMessageInt($c,0x100C,[IntPtr]0,[IntPtr]8)  # LVM_GETITEMSTATE item0 LVIS_SELECTED
  return (($st -band 8) -ne 0)
}
# dong msgbox cua pid (loai tru main hwnd). Quet 1: tim box co nut IDYES(6) -> click.
# Quet 2: nut OK/Cancel (1/2) - msgbox "hay chon..." chi co OK.
function Confirm-Box([uint32]$procId,$mainHwnd,$timeoutMs){
  for($pass=0; $pass -lt 2; $pass++){
    $sw=[Diagnostics.Stopwatch]::StartNew()
    $ids = if($pass -eq 0){ ,6 } else { 1,2 }
    while($sw.ElapsedMilliseconds -lt $timeoutMs){
      foreach($h in (Get-WindowsOfPid $procId).Keys){
        if($h -eq $mainHwnd){ continue }
        $sb=New-Object System.Text.StringBuilder 64
        [AuditWin]::GetClassNameW($h,$sb,64)|Out-Null
        if($sb.ToString() -eq '#32770'){
          foreach($bid in $ids){
            $b=[AuditWin]::GetDlgItem($h,$bid)
            if($b -ne [IntPtr]::Zero){ [AuditWin]::PostMessage($b,[AuditWin]::BM_CLICK,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null; return $bid }
          }
        }
      }
      Start-Sleep -Milliseconds 100
    }
  }
  return 0
}
function Read-Status($path){
  $r=@{links=@{}; packets=-1; totalTracks=-1; linksCount=-1; raw=@()}
  if(-not (Test-Path $path)){ return $r }
  $r.raw = Get-Content $path
  foreach($line in $r.raw){
    if($line -match '^link=(\d+) name=(\S+) state=(\d+) ip=\S+ sic=(\d+) tracks=(-?\d+) offsetMs=(-?\d+) rttMs=(-?\d+) q=(\d+)'){
      $r.links[[int]$matches[1]] = @{state=[int]$matches[3]; name=$matches[2]; sic=[int]$matches[4]; tracks=[int]$matches[5]; offset=[int]$matches[6]; rtt=[int]$matches[7]; q=[int]$matches[8]}
    } elseif($line -match '^TOTAL tracks=(-?\d+) links=(-?\d+) packets=(-?\d+)'){
      $r.totalTracks=[int]$matches[1]; $r.linksCount=[int]$matches[2]; $r.packets=[int]$matches[3]
    }
  }
  return $r
}
function RadarPid([string]$d){
  $id = $script:radarPids[$d]
  if(-not $id){ return 0 }
  $p=Get-Process -Id $id -ErrorAction SilentlyContinue
  if($p){ return $id } else { return 0 }
}
function HealthStr(){
  $a=@()
  foreach($d in "r1","r2","r3"){ $a += ("{0}={1}" -f $d, $(if(RadarPid $d){"1"}else{"0"})) }
  $s=Read-Status $statusPath
  $l=@()
  foreach($i in 1,2,3){
    if($s.links.ContainsKey($i)){ $l += ("l{0}(s{1},t{2},q{3})" -f $i,$s.links[$i].state,$s.links[$i].tracks,$s.links[$i].q) }
    else { $l += "l$i(?)" }
  }
  return ($a -join " ") + " | " + ($l -join " ")
}
function ShotAll($tag){
  foreach($procId in $script:pids){
    $h=Get-MainHwnd $procId "RadarSim"
    if($h -eq [IntPtr]::Zero){ $h=Get-MainHwnd $procId "C2Center" }
    if($h -ne [IntPtr]::Zero){
      try{
        $r=New-Object B4Win+RECT
        [B4Win]::GetWindowRect($h,[ref]$r)|Out-Null
        $bmp=New-Object System.Drawing.Bitmap(($r.Right-$r.Left),($r.Bottom-$r.Top))
        $g=[System.Drawing.Graphics]::FromImage($bmp)
        [B4Win]::PrintWindow($h,$g.GetHdc(),2)|Out-Null; $g.ReleaseHdc(); $g.Dispose()
        $bmp.Save(("$logs\\audit_shot_" + $tag + "_pid" + $procId + ".png"),[System.Drawing.Imaging.ImageFormat]::Png)
        $bmp.Dispose()
      } catch {}
    }
  }
}

try {
Add-Type -AssemblyName System.Drawing | Out-Null

# ---------- chuan bi thu muc + ini ----------
if(Test-Path $run){ Remove-Item $run -Recurse -Force }
foreach($d in "r1","r2","r3","c2"){ New-Item -ItemType Directory -Force -Path ("$run\\" + $d) | Out-Null }
Get-Process RadarSim,C2Center -ErrorAction SilentlyContinue | Where-Object { try{ $_.Path -like (Join-Path $root 'build\\run\\*') }catch{ $false } } | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 500

$rel="$root\\bin\\Win32\\Release"
foreach($d in "r1","r2","r3"){ Copy-Item "$rel\\RadarSim.exe" ("$run\\" + $d + "\\") -Force }
Copy-Item "$rel\\C2Center.exe" "$run\\c2\\" -Force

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
"@ | Set-Content -Path ("$dir\\radar.ini") -Encoding ASCII
}
function WriteC2Ini($path,$en){
  @"
[Center]
Uid=2
BindIp=0.0.0.0
TimeScale=20

[Radar1]
Ip=127.0.0.1
Port=8000
Enabled=$en

[Radar2]
Ip=127.0.0.1
Port=8100
Enabled=$en

[Radar3]
Ip=127.0.0.1
Port=8200
Enabled=$en

[View]
CenterLat=21.05
CenterLon=105.8
RangeKm=0
"@ | Set-Content -Path $path -Encoding ASCII
}
WriteRadarIni "$run\\r1" 11 8000 21.03 105.85 3 0 $false
WriteRadarIni "$run\\r2" 12 8100 20.90 106.10 3 5 $false
WriteRadarIni "$run\\r3" 13 8200 21.20 105.60 3 -3 $true
WriteC2Ini "$run\\c2\\c2center.ini" 1

$statusPath="$run\\c2\\c2center_status.txt"
$mainHwnds=@{}
$script:radarPids=@{}

# ---------- BUOC 0/1: khoi dong + baseline ----------
foreach($d in "r1","r2","r3"){
  $p=Start-Process -FilePath (Join-Path (Join-Path $run $d) 'RadarSim.exe') -WorkingDirectory (Join-Path $run $d) -PassThru
  $script:pids+=$p.Id
  $script:radarPids[$d]=$p.Id
}
Start-Sleep -Seconds 2
foreach($port in 8000,8100,8200){
  if(-not (netstat -an -p UDP | Select-String (":" + $port + "\s"))){ Anomaly ("port " + $port + " chua listen truoc khi mo C2Center") }
}
$c2p=Start-Process -FilePath "$run\\c2\\C2Center.exe" -WorkingDirectory "$run\\c2" -PassThru
$script:pids+=$c2p.Id
for($k=1; $k -le 20; $k++){
  Start-Sleep -Seconds 1
  if($k % 5 -eq 0){ Log ("HEALTH t=" + $k + "s " + (HealthStr)) }
}
foreach($pid2 in $script:pids){
  $h=Get-MainHwnd $pid2 "RadarSim"
  if($h -eq [IntPtr]::Zero){ $h=Get-MainHwnd $pid2 "C2Center" }
  $mainHwnds[$pid2]=$h
}
$st=Read-Status $statusPath
Log ("STATUS BASELINE:"); foreach($l in $st.raw){ Log ("  "+$l) }
$script:metric.baselinePackets=$st.packets
$okB = $true
if($st.links.Count -ne 3){ Fail "1_baseline" ("links=" + $st.links.Count + " (mong 3)"); $okB=$false }
foreach($i in 1,2,3){
  if(-not $st.links.ContainsKey($i)){ Fail "1_baseline" "thieu link $i"; $okB=$false; continue }
  $L=$st.links[$i]
  if($L.state -ne 3){ Fail "1_baseline" ("link" + $i + " state=" + $L.state + " (mong 3)"); $okB=$false }
  if($L.q -ne 2){ Fail "1_baseline" ("link" + $i + " q=" + $L.q + " (mong 2)"); $okB=$false }
}
if($okB){
  Pass "1_baseline" ("3 link state=3 q=2; tracks l1=" + $st.links[1].tracks + " l2=" + $st.links[2].tracks + " l3=" + $st.links[3].tracks + "; offset l1=" + $st.links[1].offset + " l2=" + $st.links[2].offset + " l3=" + $st.links[3].offset + "; packets=" + $st.packets)
  if($st.links[3].tracks -eq 0){ Anomaly ("link3 (r3, bounds nho) tracks=0 ngay tai baseline t=20s (SeedTracks=3); state van=3") }
}
Log ("HEALTH sau baseline " + (HealthStr))

# ---------- BUOC 2: keep-alive 7 s ----------
$p0=$st.packets; $prev=-1; $incOk=$true
$offDrift=@{1=0;2=0;3=0}; $qOk=$true
for($k=0; $k -lt 7; $k++){
  Start-Sleep -Seconds 1
  $s=Read-Status $statusPath
  if($s.packets -lt 0){ Log "status mat trong keep-alive"; $incOk=$false; continue }
  if($prev -ge 0 -and $s.packets -le $prev){ $incOk=$false }
  $prev=$s.packets
  foreach($i in 1,2,3){
    if(-not $s.links.ContainsKey($i)){ continue }
    $d=[math]::Abs($s.links[$i].offset - $st.links[$i].offset)
    if($d -gt $offDrift[$i]){ $offDrift[$i]=$d }
    if($s.links[$i].q -ne 2){ $qOk=$false }
  }
}
$delta=$prev-$p0
$script:metric.deltaPackets=$delta
if($incOk -and $qOk -and $offDrift[1] -le 50 -and $offDrift[2] -le 50 -and $offDrift[3] -le 50 -and $delta -gt 0){
  Pass "2_keepalive" ("delta packets=" + $delta + " trong 7s; q=2; drift offset l1/l2/l3=" + $offDrift[1] + "/" + $offDrift[2] + "/" + $offDrift[3] + " ms")
} else {
  Fail "2_keepalive" ("delta=" + $delta + " incOk=$incOk qOk=$qOk drift=" + $offDrift[1] + "/" + $offDrift[2] + "/" + $offDrift[3])
}
Log ("HEALTH sau keepalive " + (HealthStr))

# ---------- BUOC 3: timeout/reconnect r2 ----------
$r2pid = RadarPid "r2"
if(-not $r2pid){ Fail "3_timeout" "khong tim thay pid r2" }
else{
  Stop-Process -Id $r2pid -Force
  $t0=[Diagnostics.Stopwatch]::StartNew()
  $timeoutMs=-1; $stateSeen=-1; $trSeen=-1
  while($t0.ElapsedMilliseconds -lt 30000){
    Start-Sleep -Seconds 1
    $s=Read-Status $statusPath
    if($s.links.ContainsKey(2) -and $s.links[2].state -ne 3){
      $timeoutMs=$t0.ElapsedMilliseconds; $stateSeen=$s.links[2].state; $trSeen=$s.links[2].tracks
      if($s.links[2].tracks -eq 0){ break }
      $timeoutMs=-1
    }
  }
  $script:metric.timeoutMs=$timeoutMs
  if($timeoutMs -ge 0){
    if($timeoutMs -ge 8000 -and $timeoutMs -le 13000){
      Pass "3_timeout" ("link2 state!=3 sau " + $timeoutMs + " ms (state=" + $stateSeen + ", tracks=" + $trSeen + "; ky vong ~9000-11000)")
    } else {
      Fail "3_timeout" ("timeout=" + $timeoutMs + " ms ngoai 8-13 s (state=" + $stateSeen + ", tracks=" + $trSeen + ")")
    }
  } else {
    Fail "3_timeout" ("30 s: link2 van state=3 (last state=" + $stateSeen + ", tracks=" + $trSeen + ")")
  }
  # chay lai r2
  $p=Start-Process -FilePath "$run\\r2\\RadarSim.exe" -WorkingDirectory "$run\\r2" -PassThru
  $script:pids+=$p.Id
  $script:radarPids["r2"]=$p.Id
  Start-Sleep -Seconds 2
  $mainHwnds[$p.Id]=Get-MainHwnd $p.Id "RadarSim"
  $t0=[Diagnostics.Stopwatch]::StartNew()
  $reconMs=-1; $reconOff=-1; $reconTr=-1
  while($t0.ElapsedMilliseconds -lt 30000){
    Start-Sleep -Seconds 1
    $s=Read-Status $statusPath
    if($s.links.ContainsKey(2) -and $s.links[2].state -eq 3 -and $s.links[2].offset -ge 4500 -and $s.links[2].offset -le 5500){
      $reconMs=$t0.ElapsedMilliseconds; $reconOff=$s.links[2].offset; $reconTr=$s.links[2].tracks; break
    }
  }
  $script:metric.reconnectMs=$reconMs
  if($reconMs -ge 0){ Pass "3_reconnect" ("link2 state=3 lai sau " + $reconMs + " ms; offset=" + $reconOff + " ms (ky vong ~+5000); tracks=" + $reconTr) }
  else { Fail "3_reconnect" ("30 s khong phuc hoi; " + (HealthStr)) }
}
Log ("HEALTH sau buoc 3 " + (HealthStr))

# ---------- BUOC 4: DEL qua nut 1013 ----------
# Dac ta goi link3 (r3), nhung r3 tracks=0 tu baseline (bounds nho) -> list rong, khong co gi de xoa.
# Do co che that (DEL -> TSE -> center xoa track, state giu 3) tren r1 (link1, co track song). Bat thuong da ghi o baseline.
$r1pid = RadarPid "r1"
if(-not $r1pid){ Fail "4_del" "khong tim thay pid r1" }
else{
  $h1=$mainHwnds[$r1pid]
  if(-not $h1 -or $h1 -eq [IntPtr]::Zero){ $h1=Get-MainHwnd $r1pid "RadarSim" }
  $cnt0=Get-ListCount $h1 1003
  Log ("DEL: track list count truoc=" + $cnt0)
  if($cnt0 -le 0){ Fail "4_del" ("list track rong (count=" + $cnt0 + ")") }
  else{
    $tDel=[Diagnostics.Stopwatch]::StartNew()
    $nDel=0; $confirmed=0
    while($nDel -lt 8){
      $cnt=Get-ListCount $h1 1003
      if($cnt -le 0){ break }
      $selOk=Select-ListItem0 $h1 1003
      Log ("DEL: select item0 (click)=" + $selOk)
      if(-not $selOk){ Log "DEL: khong chon duoc item - dung"; break }
      [B4Win]::PostMessage($h1,[B4Win]::WM_COMMAND,[IntPtr]1013,[IntPtr]::Zero)|Out-Null
      $bid=Confirm-Box $r1pid $h1 3000
      if($bid -eq 6){ $confirmed++ } else { Log ("DEL: khong xac nhan duoc msgbox Yes (bid=" + $bid + ")"); break }
      $nDel++
      Start-Sleep -Milliseconds 300
    }
    $tDel.Stop()
    $cntAfter=Get-ListCount $h1 1003
    $t0=[Diagnostics.Stopwatch]::StartNew()
    $delMs=-1; $stState=-1; $stQ=-1
    while($t0.ElapsedMilliseconds -lt 20000){
      Start-Sleep -Seconds 1
      $s=Read-Status $statusPath
      if($s.links.ContainsKey(1) -and $s.links[1].tracks -eq 0){
        $delMs=$t0.ElapsedMilliseconds; $stState=$s.links[1].state; $stQ=$s.links[1].q; break
      }
    }
    $script:metric.delMs=$delMs
    if($delMs -ge 0 -and $stState -eq 3 -and $cntAfter -eq 0){
      Pass "4_del" ("xoa " + $nDel + " track tren r1 bang nut DEL(1013) trong " + $tDel.ElapsedMilliseconds + " ms; link1 tracks=0 sau " + $delMs + " ms, state van=3 q=" + $stQ)
    }
    elseif($delMs -ge 0){ Fail "4_del" ("link1 tracks=0 sau " + $delMs + " ms nhung state=" + $stState + " q=" + $stQ) }
    else { Fail "4_del" ("20 s: link1 tracks van=" + (Read-Status $statusPath).links[1].tracks + " (nDel=" + $nDel + ", confirmed=" + $confirmed + ", list con=" + $cntAfter + ")") }
  }
}
Log ("HEALTH sau buoc 4 " + (HealthStr))

# ---------- BUOC 5: dong C2Center bang WM_CLOSE ----------
$hC2=$mainHwnds[$c2p.Id]
if(-not $hC2 -or $hC2 -eq [IntPtr]::Zero){ $hC2=Get-MainHwnd $c2p.Id "C2Center" }
$t0=[Diagnostics.Stopwatch]::StartNew()
[B4Win]::PostMessage($hC2,[B4Win]::WM_CLOSE,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
$gone=WaitPidGone $c2p.Id 8000
$t0.Stop()
$closeC2Ms=$t0.ElapsedMilliseconds
$script:metric.closeC2Ms=$closeC2Ms
if($gone){ Pass "5_close_c2" ("C2Center thoat sau " + $closeC2Ms + " ms (<8000)") }
else { Fail "5_close_c2" ("C2Center chua thoat sau " + $closeC2Ms + " ms") }
# doc IDC_LIST_SESS cua tung RadarSim: ngay va sau 3 s
function SessCounts(){
  $c=@(); $dead=@()
  foreach($d in "r1","r2","r3"){
    $p=RadarPid $d
    if(-not $p){ $dead+=$d; continue }
    $h=Get-MainHwnd $p "RadarSim"
    if($h -eq [IntPtr]::Zero){ $dead+=$d; continue }
    $c += (Get-ListCount $h 1002)
  }
  return @{counts=$c; dead=($dead -join ",")}
}
$m1=SessCounts
Start-Sleep -Seconds 3
$m2=SessCounts
$script:metric.sessionsAfterC2=($m1.counts -join ",") + "/" + ($m2.counts -join ",")
$allZero = (($m1.counts | Where-Object { $_ -eq 0 }).Count -eq $m1.counts.Count) -and (($m2.counts | Where-Object { $_ -eq 0 }).Count -eq $m2.counts.Count)
if($m2.counts.Count -eq 3 -and (($m2.counts | Where-Object { $_ -eq 0 }).Count -eq 3)){ Pass "5_sessions_closed" ("IDC_LIST_SESS sau 3s: " + ($m2.counts -join ",") + " (mong 0,0,0); ngay sau dong: " + ($m1.counts -join ",")) }
else {
  Fail "5_sessions_closed" ("IDC_LIST_SESS ngay/3s: " + $script:metric.sessionsAfterC2 + (", radar da chet/khong doc duoc: " + $m2.dead))
  if($m2.dead){ Anomaly ("radar khong con song khi buoc 5 chay: " + $m2.dead) }
}
Log ("HEALTH sau buoc 5 " + (HealthStr))

# ---------- BUOC 6: dong tung RadarSim (dung bang pid da luu) ----------
$maxClose=0; $closeDetail=@()
$radarPidsNow = $script:radarPids.Values | Where-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue }
foreach($pid3 in $radarPidsNow){
  $h=Get-MainHwnd $pid3 "RadarSim"
  $t0=[Diagnostics.Stopwatch]::StartNew()
  if($h -ne [IntPtr]::Zero){ [B4Win]::PostMessage($h,[B4Win]::WM_CLOSE,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null }
  else { Stop-Process -Id $pid3 -Force }
  $g=WaitPidGone $pid3 5000
  $t0.Stop()
  $closeDetail += ($pid3.ToString() + ":" + $t0.ElapsedMilliseconds + "ms")
  if($t0.ElapsedMilliseconds -gt $maxClose){ $maxClose=$t0.ElapsedMilliseconds }
}
Start-Sleep -Seconds 1
$still = $script:radarPids.Values | Where-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue }
$ports=""; foreach($port in 8000,8100,8200){ if(netstat -an -p UDP | Select-String (":" + $port + "\s")){ $ports += ("$port ") } }
$script:metric.closeRadarMs=$maxClose
$script:metric.portsFree = ($ports -eq "")
if(-not $still -and $ports -eq "" -and $maxClose -lt 5000){ Pass "6_close_radars" ("max close=" + $maxClose + " ms (<5000); chi tiet: " + ($closeDetail -join " ") + "; ports 8000/8100/8200 trong") }
else { Fail "6_close_radars" ("max close=" + $maxClose + " ms; ports con mo: '" + $ports + "'; con process=" + @($still).Count + "; chi tiet: " + ($closeDetail -join " ")) }

# ---------- BUOC 7: C2Center 0 radar enabled ----------
WriteC2Ini "$run\\c2\\c2center.ini" 0
$c2p2=Start-Process -FilePath "$run\\c2\\C2Center.exe" -WorkingDirectory "$run\\c2" -PassThru
$script:pids+=$c2p2.Id
Start-Sleep -Seconds 5
$hC2b=Get-MainHwnd $c2p2.Id "C2Center"
$winOk = ($hC2b -ne [IntPtr]::Zero)
if($winOk){ [B4Win]::PostMessage($hC2b,[B4Win]::WM_COMMAND,[IntPtr]1015,[IntPtr]::Zero)|Out-Null; Start-Sleep -Seconds 5 }
$stB=Read-Status $statusPath
Log ("STATUS NOENABLED:"); foreach($l in $stB.raw){ Log ("  "+$l) }
$allZero = $true
foreach($i in 1,2,3){ if(-not $stB.links.ContainsKey($i) -or $stB.links[$i].state -ne 0){ $allZero=$false } }
$script:metric.noEnabledOk = ($allZero -and $stB.linksCount -eq 3 -and $winOk)
if($script:metric.noEnabledOk){ Pass "7_no_enabled" ("links=" + $stB.linksCount + " state=0,0,0; window song; Start khong mo link; packets=" + $stB.packets) }
else { Fail "7_no_enabled" ("winOk=$winOk linksCount=" + $stB.linksCount + " states=" + (($stB.links.Values | ForEach-Object { $_.state }) -join ",")) }
$t0=[Diagnostics.Stopwatch]::StartNew()
$hC2b=Get-MainHwnd $c2p2.Id "C2Center"
[B4Win]::PostMessage($hC2b,[B4Win]::WM_CLOSE,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
$g=WaitPidGone $c2p2.Id 8000
$t0.Stop()
if($g){ Pass "7_close_c2_noenabled" ("thoat sau " + $t0.ElapsedMilliseconds + " ms") }
else { Fail "7_close_c2_noenabled" ("chua thoat sau " + $t0.ElapsedMilliseconds + " ms") }

# ---------- PROBE r3 standalone ----------
Log "R3PROBE: chay r3 mot minh 70 s"
$p3=Start-Process -FilePath "$run\\r3\\RadarSim.exe" -WorkingDirectory "$run\\r3" -PassThru
$probeAlive=@()
for($k=1; $k -le 70; $k++){
  Start-Sleep -Seconds 1
  $alive = -not $p3.HasExited
  $probeAlive += (("t" + $k + ":") + $(if($alive){"1"}else{"0"}))
  if(-not $alive){ break }
}
if($p3.HasExited){
  $ec=$p3.ExitCode
  Anomaly ("R3PROBE: r3 standalone CHET tai t=" + $probeAlive.Count + " s, ExitCode=" + ("0x{0:X}" -f $ec) + " (" + $ec + ")")
} else {
  Log "R3PROBE: r3 standalone song ca 70 s"
  Stop-Process -Id $p3.Id -Force -ErrorAction SilentlyContinue
}

} catch {
  Log ("EXCEPTION: " + $_.Exception.Message + " @ " + $_.InvocationInfo.PositionMessage)
  $script:failAny=$true
  try{ ShotAll "exception" } catch {}
} finally {
  foreach($procId in $script:pids){ try{ Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue } catch {} }
  Get-Process RadarSim,C2Center -ErrorAction SilentlyContinue | Where-Object { try{ $_.Path -like (Join-Path $root 'build\\run\\*') }catch{ $false } } | Stop-Process -Force -ErrorAction SilentlyContinue
}

Log "--- TONG KET ---"
foreach($k in $script:res.Keys | Sort-Object){ Log ("  " + $k + ": " + $script:res[$k]) }
Log ("METRICS: baselinePackets=" + $script:metric.baselinePackets + " deltaPackets=" + $script:metric.deltaPackets + " timeoutMs=" + $script:metric.timeoutMs + " reconnectMs=" + $script:metric.reconnectMs + " delMs=" + $script:metric.delMs + " closeC2Ms=" + $script:metric.closeC2Ms + " sessionsAfterC2=" + $script:metric.sessionsAfterC2 + " closeRadarMs=" + $script:metric.closeRadarMs + " portsFree=" + $script:metric.portsFree + " noEnabledOk=" + $script:metric.noEnabledOk)
foreach($a in $script:anomaly){ Log ("  BAT THUONG: " + $a) }
Log ("AUDIT RESULT: " + $(if($script:failAny){"FAIL"}else{"PASS"}))
Log "ALLDONE"
if($script:failAny){ exit 1 } else { exit 0 }
