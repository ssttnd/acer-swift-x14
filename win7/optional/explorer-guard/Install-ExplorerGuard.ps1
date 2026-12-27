param([switch]$Uninstall,[string]$ExplorerSource,[string]$Log="$env:TEMP\explorer-guard.log")
# Run elevated. Installs the fallback explorer and the guard, keeps Windhawk mods out of the fallback.
$ErrorActionPreference='Stop'; $d="$env:ProgramFiles\ExplorerGuard"; $wk='HKLM:\SOFTWARE\Windhawk\Engine\Settings'; $run='HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run'
try{
  if($Uninstall){ Get-Process ExplorerGuard -EA SilentlyContinue | Stop-Process -Force; Remove-ItemProperty $run ExplorerGuard -EA SilentlyContinue
    $x=(Get-ItemProperty $wk).Exclude -split '\|' | ? { $_ -and $_ -ne "$d\*" }; Set-ItemProperty $wk Exclude ($x -join '|'); 'uninstalled' | Set-Content $Log; exit }
  $v=(Get-AuthenticodeSignature "$ExplorerSource\explorer.exe").Status; if($v -ne 'Valid'){ throw "explorer signature $v" }
  New-Item -ItemType Directory -Force "$d\en-US" | Out-Null
  Copy-Item "$ExplorerSource\explorer.exe" $d -Force; Copy-Item "$ExplorerSource\en-US\explorer.exe.mui" "$d\en-US" -Force
  & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe "/out:$d\ExplorerGuard.exe" "$PSScriptRoot\ExplorerGuard.cs" | Out-String | Set-Content $Log
  if($LASTEXITCODE){ throw 'compile failed' }
  $x=@((Get-ItemProperty $wk).Exclude -split '\|' | ? { $_ }); if($x -notcontains "$d\*"){ Set-ItemProperty $wk Exclude (($x + "$d\*") -join '|') }
  Set-ItemProperty $run ExplorerGuard "`"$d\ExplorerGuard.exe`""
  "installed; windhawk exclude=$((Get-ItemProperty $wk).Exclude)" | Add-Content $Log
}catch{ "ERROR $_" | Add-Content $Log }
