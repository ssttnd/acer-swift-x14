# Installs the Windows 7 style Windows Defender window and opens it from the Control Panel, the Start menu and windowsdefender: links.
# Needs the Windows 7 MsMpRes.dll in "Program Files\Defender-7". Enlarged pictures (optional): %ProgramData%\Windhawk\hidpi-art\MsMpRes.dll\<id>.png
param([switch]$Uninstall,[switch]$AdminPart,[string]$Built,[string]$Log="$env:TEMP\win7-defender.log")
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Defender-7"; $exe="$dir\MSASCui.exe"; $old="$dir\MSASCui.win7.exe"; $lnk="$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Windows Defender.lnk"
$ngen="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\ngen.exe"
if($AdminPart){
  try{
    if($Uninstall){ & $ngen uninstall $exe /nologo | Out-Null; Remove-Item $lnk,$exe -EA SilentlyContinue; if(Test-Path $old){ Move-Item $old $exe } }
    else{
      if(-not (Test-Path "$dir\MsMpRes.dll")){ throw "$dir\MsMpRes.dll is missing" }
      if((Test-Path $exe) -and -not (Test-Path $old)){ Move-Item $exe $old } # the Control Panel item (protected by the system) starts this name
      Copy-Item $Built $exe -Force
      $l=(New-Object -ComObject WScript.Shell).CreateShortcut($lnk); $l.TargetPath=$exe; $l.IconLocation="$dir\MsMpRes.dll,-103"; $l.Description='Protection against spyware and potentially unwanted software'; $l.Save()
      & $ngen install $exe /nologo | Out-Null # native image: opens in about half a second instead of three
    }
    'admin part ok' | Set-Content $Log
  }catch{ "ERROR $_" | Set-Content $Log }
  return
}
$out="$env:TEMP\win7-defender-build"; if(-not $Uninstall){ & "$PSScriptRoot\build.ps1" -OutDir $out }
$a="-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -AdminPart -Built `"$out\WindowsDefender.exe`" -Log `"$Log`""; if($Uninstall){ $a+=' -Uninstall' }
Start-Process powershell.exe -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList $a; $r=Get-Content $Log; $r; if($r -match 'ERROR'){ return }
$k='HKCU:\Software\Classes\windowsdefender'
if($Uninstall){ Remove-Item $k -Recurse -EA SilentlyContinue; return }
New-Item "$k\shell\open\command" -Force | Out-Null; Set-Item $k 'URL:windowsdefender'; Set-ItemProperty $k 'URL Protocol' ''; Set-Item "$k\shell\open\command" "`"$exe`""
'installed'
