# Installs "Get Programs" and "Windows Update": exe to Program Files (admin), Start menu shortcuts and link handlers.
param([switch]$Uninstall,[switch]$AdminPart,[string]$Built,[string]$Log="$env:TEMP\win7-programs.log")
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Win7Programs"; $exe="$dir\Win7Programs.exe"; $sm="$env:ProgramData\Microsoft\Windows\Start Menu\Programs"
$store='HKCU:\Software\Classes\ms-windows-store'; $wu='HKCU:\Software\Classes\CLSID\{36eef7db-88ad-4e81-ad49-0e313f0c35f8}'
if($AdminPart){
  try{
    if($Uninstall){ Remove-Item $dir -Recurse -Force -EA SilentlyContinue; Remove-Item "$sm\Get Programs.lnk" -EA SilentlyContinue
      $l=(New-Object -ComObject WScript.Shell).CreateShortcut("$sm\Windows Update.lnk"); $l.TargetPath="$env:WINDIR\explorer.exe"; $l.Arguments='shell:::{36eef7db-88ad-4e81-ad49-0e313f0c35f8}'; $l.Save() } # back to the original page
    else{
      New-Item -ItemType Directory -Force $dir | Out-Null; $old="$exe.old"; Remove-Item $old -EA SilentlyContinue; if((Test-Path $exe) -and -not (Test-Path $old)){ Rename-Item $exe "Win7Programs.exe.old" } # an open window keeps the old file
      Copy-Item $Built $exe -Force; & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\ngen.exe" install $exe /nologo | Out-Null # opens in 0.6 s instead of 3
      $w=New-Object -ComObject WScript.Shell
      $links=@{Name='Get Programs';Arg='';Icon='appwiz.cpl,-1500';Text='Find and install programs from the Internet'},@{Name='Windows Update';Arg='/update';Icon='wucltux.dll,-1';Text='Check for software and driver updates'}
      foreach($s in $links){ $l=$w.CreateShortcut("$sm\$($s.Name).lnk"); $l.TargetPath=$exe; $l.Arguments=$s.Arg; $l.IconLocation="$env:WINDIR\System32\$($s.Icon)"; $l.Description=$s.Text; $l.Save() }
    }
    'admin part ok' | Set-Content $Log
  }catch{ "ERROR $_" | Set-Content $Log }
  return
}
$out="$env:TEMP\win7-programs-build"; if(-not $Uninstall){ & "$PSScriptRoot\build.ps1" -OutDir $out }
$a="-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -AdminPart -Built `"$out\Win7Programs.exe`" -Log `"$Log`""; if($Uninstall){ $a+=' -Uninstall' }
Start-Process powershell.exe -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList $a; $r=Get-Content $Log; $r; if($r -match 'ERROR'){ return }
if($Uninstall){ Remove-Item $wu -Recurse -EA SilentlyContinue; Remove-Item $store -Recurse -EA SilentlyContinue; 'Removed. To send Store links to the browser again, run Install-StoreLinkHandler.ps1 from ltsc-no-store.'; return }
foreach($p in @{Key=$store;Cmd="`"$exe`" `"%1`""},@{Key=$wu;Cmd="`"$exe`" /update /replace"}){ New-Item "$($p.Key)\shell\open\command" -Force | Out-Null; Set-Item "$($p.Key)\shell\open\command" $p.Cmd }
Set-Item $store 'URL:ms-windows-store'; Set-ItemProperty $store 'URL Protocol' ''; 'installed'
