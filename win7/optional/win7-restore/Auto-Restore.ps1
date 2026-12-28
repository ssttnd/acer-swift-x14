# Runs as SYSTEM from Task Scheduler.
#   Boot : after a Windows update (new build, or explorer.exe replaced) puts the Windows 7 files back.
#   Uac  : if consent.exe keeps crashing, puts back the UAC files that came with this Windows build.
param([ValidateSet('Boot','Uac')][string]$Mode='Boot',[switch]$Test)
$here=$PSScriptRoot; $log="$here\auto.log"; $s="$env:WINDIR\System32"
function Say($t){ "$(Get-Date -f 'yyyy-MM-dd HH:mm:ss') [$Mode] $t" | Add-Content $log }
$cv=Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'; $build="$($cv.CurrentBuild).$($cv.UBR)"
$rows=@(Import-Csv "$here\manifest.csv"); $skipFile="$here\skip-uac.txt"
$uac='\\System32\\(consent\.exe|wincredui\.dll)$'
function Test-Same($r){ (Test-Path -LiteralPath $r.Dst) -and (Get-FileHash -LiteralPath $r.Dst).Hash -eq $r.Sha }

if($Mode -eq 'Uac'){
  $n=@(Get-WinEvent -FilterHashtable @{LogName='Application';ProviderName='Application Error';Id=1000;StartTime=(Get-Date).AddMinutes(-15)} -EA SilentlyContinue | ? { $_.Properties[0].Value -eq 'consent.exe' }).Count
  if($n -lt 2 -and -not $Test){ Say "consent.exe crashes in 15 min: $n, waiting"; exit }
  $pair=@($rows | ? Dst -match $uac); if(@($pair | ? { Test-Same $_ }).Count -eq 0){ Say 'stock UAC files already in use'; exit }
  $bad=@('consent.exe','wincredui.dll' | ? { -not (Test-Path "$here\stock\$_") -or (Get-AuthenticodeSignature "$here\stock\$_").Status -ne 'Valid' })
  if($bad){ Say "no valid stock copy: $bad"; exit }
  if($Test){ Say 'test: would switch to the stock UAC files'; exit }
  foreach($f in 'consent.exe','wincredui.dll'){ $d="$s\$f"; $a="$here\file-acl.txt"
    icacls $d /save $a | Out-Null; takeown /f $d /a | Out-Null; icacls $d /grant '*S-1-5-32-544:F' '*S-1-5-18:F' | Out-Null
    $w="$d.w10new"; $gone="C:\Win7RestoreOld\$f.$(Get-Date -f yyyyMMddHHmmss)"; Copy-Item "$here\stock\$f" $w -Force
    [IO.File]::Move($d,$gone); try{ [IO.File]::Move($w,$d) }catch{ [IO.File]::Move($gone,$d); Say "ERROR $f $_" }
    icacls $d /setowner 'NT SERVICE\TrustedInstaller' | Out-Null; icacls $s /restore $a | Out-Null }
  $build | Set-Content $skipFile; Say "UAC kept crashing, stock files are back on $build"; exit
}

$last=Get-Content "$here\build.txt" -EA SilentlyContinue
$exp=$rows | ? Dst -eq "$env:WINDIR\explorer.exe"
if($last -eq $build -and (Test-Same $exp)){ exit }
Say "build '$last' -> '$build', restoring"
if((Get-Content $skipFile -EA SilentlyContinue) -ne $build){ Remove-Item $skipFile -EA SilentlyContinue }
# keep this build's own UAC files for the rollback
foreach($r in $rows | ? Dst -match $uac){ if(-not (Test-Same $r)){ New-Item -ItemType Directory -Force "$here\stock" | Out-Null; Copy-Item -LiteralPath $r.Dst "$here\stock\" -Force } }
$p=@{}; if(Test-Path $skipFile){ $p.Exclude=$uac }
$out=@(& "$here\Restore-Win7.ps1" @p); $sum=$out | select -Last 1; Say $sum
if($sum -notmatch '^total='){ Say 'not done, next start will try again'; exit }
& "$here\Patch-UxInit.ps1" | select -Last 1 | % { Say "uxinit: $_" }
if($last -ne $build){
  # addresses cached for the old build crash Explorer
  'local@aerexplorer-mod','disk-pie-chart' | % { Remove-Item "HKLM:\SOFTWARE\Windhawk\Engine\ModsWritable\$_\SymbolCache" -Recurse -Force -EA SilentlyContinue }; Say 'explorer mod address caches cleared'
  $new=Get-ChildItem C:\Win7RestoreOld -Directory | ? Name -match '^\d{8}-\d{6}$' | sort Name -Desc | select -First 1
  $e="$($new.FullName)\Windows\explorer.exe"; $g="$env:ProgramFiles\ExplorerGuard"
  if((Test-Path $e) -and (Test-Path $g) -and $new.CreationTime -gt (Get-Date).AddMinutes(-15) -and (Get-AuthenticodeSignature $e).Status -eq 'Valid'){
    try{ Copy-Item $e $g -Force -EA Stop; $m="$($new.FullName)\Windows\en-US\explorer.exe.mui"; if(Test-Path $m){ Copy-Item $m "$g\en-US" -Force }; Say 'fallback explorer refreshed' }catch{ Say "fallback explorer: $_" } }
}
if($sum -match 'failed=0'){ $build | Set-Content "$here\build.txt" }
if($sum -notmatch 'restored=0 .*after-restart=0'){ msg.exe * /time:600 'Windows was updated and the Windows 7 look has been put back. Please restart the computer once more.' }
Say 'done'
