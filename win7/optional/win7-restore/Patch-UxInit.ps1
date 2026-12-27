# Re-applies the unsigned-theme patch to the installed uxinit.dll, whatever its build. Run elevated after Windows updates.
param([switch]$Check)
$s='C:\Windows\System32'; $f="$s\uxinit.dll"; $log="$PSScriptRoot\uxinit.log"; "start $(Get-Date)" | Set-Content $log
function Write-Note($t){ $t | Add-Content $log; $t }
function Find-Bytes([string]$hay,[string]$rx){ @([regex]::Matches($hay,$rx,'Singleline') | % { $_.Index }) }
try{
  $enc=[Text.Encoding]::GetEncoding(28591); [byte[]]$b=[IO.File]::ReadAllBytes($f); $t=$enc.GetString($b)
  # (jump offset inside the match, pattern); XX = any byte
  $sites=@( @(20,'48 8B D7 E8 XX XX XX XX 85 C0 JJ JJ 83 64 24 28 00 48 8D 05'), @(0,'48 FF 15 XX XX XX XX 0F 1F 44 00 00 85 C0 KK KK 33 C0 EB XX 48 FF 15') )
  $changed=0
  foreach($p in $sites){
    $tok=$p[1] -split ' '; $j=[Array]::FindIndex([string[]]$tok,[Predicate[string]]{ param($q) $q -in 'JJ','KK' })
    $rx=-join ($tok | % { if($_ -in 'XX','JJ','KK'){'.'}else{'\x'+$_} }); $m=@(Find-Bytes $t $rx)
    if($m.Count -ne 1){ throw "pattern found $($m.Count) times, file left alone" }
    $o=$m[0]+$j; $cur='{0:X2}' -f $b[$o]
    if($cur -eq '90' -and $b[$o+1] -eq 0x90){ Write-Note "0x$('{0:x}' -f $o) already patched"; continue }
    $exp=if($tok[$j] -eq 'JJ'){'78'}else{'74'}; if($cur -ne $exp){ throw "unexpected byte $cur at $o" }
    $b[$o]=0x90; $b[$o+1]=0x90; $changed++; Write-Note "0x$('{0:x}' -f $o) $cur -> 90 90"
  }
  if($Check -or -not $changed){ Write-Note "check only / nothing to do, changes=$changed"; return }
  $aside="C:\Win7RestoreOld\uxinit-$(Get-Date -Format yyyyMMdd-HHmmss)"; New-Item -ItemType Directory $aside | Out-Null
  [IO.File]::WriteAllBytes("$f.new",$b); icacls $f /save "$aside\acl.txt" | Out-Null
  takeown /f $f /a | Out-Null; icacls $f /grant '*S-1-5-32-544:F' | Out-Null
  [IO.File]::Move($f,"$aside\uxinit.dll")
  try{ [IO.File]::Move("$f.new",$f) }catch{ [IO.File]::Move("$aside\uxinit.dll",$f); throw }
  icacls $f /setowner 'NT SERVICE\TrustedInstaller' | Out-Null; icacls $s /restore "$aside\acl.txt" | Out-Null
  Write-Note "installed, hash $((Get-FileHash $f).Hash.Substring(0,12)), original in $aside"
}catch{ Write-Note "ERROR $_" }
