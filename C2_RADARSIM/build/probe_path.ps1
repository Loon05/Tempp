Start-Process -FilePath 'D:\ClaudeCode\C2_RADARSIM\build\run\audit\r1\RadarSim.exe' -WorkingDirectory 'D:\ClaudeCode\C2_RADARSIM\build\run\audit\r1'
Start-Sleep 2
$p = Get-Process -Name RadarSim -ErrorAction SilentlyContinue
$p | ForEach-Object {
  try { $path = $_.Path } catch { $path = 'THROW: ' + $_.Exception.Message }
  Write-Output ('pid=' + $_.Id + ' path=[' + $path + ']')
}
$full = Join-Path (Join-Path 'D:\ClaudeCode\C2_RADARSIM\build\run\audit' 'r1') 'RadarSim.exe'
Write-Output ('full=[' + $full + ']')
if($p){ Write-Output ('match=' + (($p | Select-Object -First 1).Path -eq $full)) }
Stop-Process -Name RadarSim -Force -ErrorAction SilentlyContinue
