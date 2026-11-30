# b4_gui_lib.ps1 - helper cho B4 acceptance
Add-Type -AssemblyName System.Drawing | Out-Null
if(-not ("B4Win" -as [type])){
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Drawing;
using System.Drawing.Imaging;
public class B4Win {
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string cls, string title);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint n);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, System.Text.StringBuilder s, int n);
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  public struct RECT { public int Left,Top,Right,Bottom; }
  public const uint WM_COMMAND=0x0111, WM_SETTEXT=0x000C, WM_CLOSE=0x0010, CB_SETCURSEL=0x014E, WM_USER=0x0400;
}
"@ -ReferencedAssemblies System.Drawing
}
function FindWindowLike($substr){
  $script:found=[IntPtr]::Zero
  $cb=[B4Win+EnumProc]{ param($h,$l) if([B4Win]::IsWindow($h)){ $sb=New-Object System.Text.StringBuilder 256; [B4Win]::GetWindowTextW($h,$sb,256)|Out-Null; if($sb.ToString().Contains($substr)){ $script:found=$h; return $false } } return $true }
  [B4Win]::EnumWindows($cb,[IntPtr]::Zero)|Out-Null
  return $script:found
}
function SaveWindowPng($title,$path){
  $h=FindWindowLike $title
  if($h -eq [IntPtr]::Zero){ $h=[B4Win]::FindWindowW($null,$title) }
  if($h -eq [IntPtr]::Zero){ return $false }
  $r=New-Object B4Win+RECT
  [B4Win]::GetWindowRect($h,[ref]$r)|Out-Null
  $w=$r.Right-$r.Left; $hgt=$r.Bottom-$r.Top
  $bmp=New-Object System.Drawing.Bitmap($w,$hgt)
  $g=[System.Drawing.Graphics]::FromImage($bmp)
  $ok=$false
  try { $ok=[B4Win]::PrintWindow($h,$g.GetHdc(),2); $g.ReleaseHdc() } catch {}
  if(-not $ok){ $g.CopyFromScreen($r.Left,$r.Top,0,0,$bmp.Size) }
  $bmp.Save($path,[System.Drawing.Imaging.ImageFormat]::Png)
  $g.Dispose(); $bmp.Dispose()
  return $true
}
function SendCommand($title,$ctrlId){
  $h=FindWindowLike $title
  if($h -eq [IntPtr]::Zero){ $h=[B4Win]::FindWindowW($null,$title) }
  if($h -eq [IntPtr]::Zero){ return $false }
  $wp=[IntPtr]([int]($ctrlId -band 0xFFFF))
  return [B4Win]::PostMessage($h,[B4Win]::WM_COMMAND,$wp,[IntPtr]::Zero)
}
function SetDlgText($title,$ctrlId,$text){
  $h=[B4Win]::FindWindowW($null,$title)
  if($h -eq [IntPtr]::Zero){ return $false }
  $c=[B4Win]::GetDlgItem($h,$ctrlId)
  if($c -eq [IntPtr]::Zero){ return $false }
  [B4Win]::SendMessageW($c,[B4Win]::WM_SETTEXT,[IntPtr]::Zero,$text)|Out-Null
  return $true
}
function SendComboSel($title,$ctrlId,$index){
  $h=[B4Win]::FindWindowW($null,$title)
  if($h -eq [IntPtr]::Zero){ return $false }
  $c=[B4Win]::GetDlgItem($h,$ctrlId)
  if($c -eq [IntPtr]::Zero){ return $false }
  [B4Win]::SendMessage($c,[B4Win]::CB_SETCURSEL,[IntPtr]$index,[IntPtr]::Zero)|Out-Null
  return $true
}
function WaitPidGone($procId,$ms){
  $sw=[Diagnostics.Stopwatch]::StartNew()
  while($sw.ElapsedMilliseconds -lt $ms){
    $p=Get-Process -Id $procId -ErrorAction SilentlyContinue
    if(-not $p){ return $true }
    Start-Sleep -Milliseconds 200
  }
  return $false
}
function GetProcIdByExe($exePath){
  $name=[System.IO.Path]::GetFileNameWithoutExtension($exePath)
  $full=[System.IO.Path]::GetFullPath($exePath)
  $ps=Get-Process -Name $name -ErrorAction SilentlyContinue
  foreach($p in $ps){
    try { if($p.Path -eq $full){ return $p.Id } } catch {}
  }
  return 0
}