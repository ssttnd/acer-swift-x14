# Run elevated. Copies the tool and the saved files to Program Files (only administrators can change them there) and adds two SYSTEM tasks.
param([Parameter(Mandatory)][string]$Manifest,[string]$StockUac,[string]$Log="$env:TEMP\win7-restore-install.log")
$ErrorActionPreference='Stop'; $d="$env:ProgramFiles\Win7Restore"; "start $(Get-Date)" | Set-Content $Log
try{
  New-Item -ItemType Directory -Force "$d\files","$d\stock" | Out-Null
  Copy-Item "$PSScriptRoot\Restore-Win7.ps1","$PSScriptRoot\Patch-UxInit.ps1","$PSScriptRoot\Auto-Restore.ps1" $d -Force
  $rows=@(Import-Csv $Manifest | % { $t="$d\files\$($_.Sha)"; if(-not (Test-Path $t)){ Copy-Item -LiteralPath $_.Src $t }
    if((Get-FileHash $t).Hash -ne $_.Sha){ throw "bad copy of $($_.Src)" }; [pscustomobject]@{Src=$t;Dst=$_.Dst;Sha=$_.Sha;Set=$_.Set} })
  $rows | Export-Csv "$d\manifest.csv" -NoTypeInformation -Encoding UTF8; "files $($rows.Count)" | Add-Content $Log
  if($StockUac){ foreach($f in 'consent.exe','wincredui.dll'){ if((Get-AuthenticodeSignature "$StockUac\$f").Status -ne 'Valid'){ throw "stock $f not signed" }; Copy-Item "$StockUac\$f" "$d\stock" -Force } }
  $ps="$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"; $arg='-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "'+$d+'\Auto-Restore.ps1" -Mode '
  $pr=New-ScheduledTaskPrincipal -UserId 'S-1-5-18' -RunLevel Highest
  $st=New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit (New-TimeSpan -Minutes 20)
  Register-ScheduledTask 'Win7Restore' -Action (New-ScheduledTaskAction -Execute $ps -Argument ($arg+'Boot')) -Trigger (New-ScheduledTaskTrigger -AtStartup) -Principal $pr -Settings $st -Force | Out-Null
  $ev=New-CimInstance -CimClass (Get-CimClass MSFT_TaskEventTrigger root/Microsoft/Windows/TaskScheduler) -ClientOnly
  $ev.Enabled=$true; $ev.Subscription='<QueryList><Query Id="0" Path="Application"><Select Path="Application">*[System[Provider[@Name="Application Error"] and EventID=1000]] and *[EventData[Data="consent.exe"]]</Select></Query></QueryList>'
  Register-ScheduledTask 'Win7Restore UAC rollback' -Action (New-ScheduledTaskAction -Execute $ps -Argument ($arg+'Uac')) -Trigger $ev -Principal $pr -Settings $st -Force | Out-Null
  # self-test through the real SYSTEM task: a probe file with wrong content must come back
  $good="$d\files\probe"; 'good' | Set-Content $good; $probe="$d\selftest\probe.txt"; New-Item -ItemType Directory -Force "$d\selftest" | Out-Null; 'wrong' | Set-Content $probe
  Copy-Item "$d\manifest.csv" "$d\manifest.keep" -Force
  try{
    @($rows)+[pscustomobject]@{Src=$good;Dst=$probe;Sha=(Get-FileHash $good).Hash;Set='test'} | Export-Csv "$d\manifest.csv" -NoTypeInformation -Encoding UTF8
    '19044.0' | Set-Content "$d\build.txt"; Start-ScheduledTask 'Win7Restore'; Start-Sleep 3
    for($i=0;$i -lt 70 -and (Get-ScheduledTask 'Win7Restore').State -eq 'Running';$i++){ Start-Sleep 1 }
    "selftest probe='$(Get-Content $probe)' build=$(Get-Content "$d\build.txt")" | Add-Content $Log
  } finally { Copy-Item "$d\manifest.keep" "$d\manifest.csv" -Force; Remove-Item "$d\manifest.keep","$d\selftest",$good -Recurse -Force -EA SilentlyContinue }
  & "$d\Auto-Restore.ps1" -Mode Uac -Test
  Get-Content "$d\auto.log" | Add-Content $Log; 'done' | Add-Content $Log
}catch{ "ERROR $_" | Add-Content $Log }
