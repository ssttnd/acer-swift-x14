# Installs the Windows 7 style Disk Defragmenter and opens it from the Start menu and from the drive properties.
param([switch]$Uninstall,[switch]$AdminPart,[string]$Built,[string]$Log="$env:TEMP\win7-defrag.log")
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\DiskDefragmenter"; $exe="$dir\DiskDefragmenter.exe"
if($AdminPart){
  try{
    $target=if($Uninstall){ "$env:WINDIR\System32\dfrgui.exe" }else{ $exe }
    if(-not $Uninstall){ New-Item -ItemType Directory -Force $dir | Out-Null; Copy-Item $Built $exe -Force }
    $w=New-Object -ComObject WScript.Shell
    Get-ChildItem "$env:ProgramData\Microsoft\Windows\Start Menu\Programs" -Recurse -Filter *.lnk | % { $l=$w.CreateShortcut($_.FullName)
      if([IO.Path]::GetFileName($l.TargetPath) -in 'dfrgui.exe','DiskDefragmenter.exe'){ $l.TargetPath=$target; $l.IconLocation="$env:WINDIR\System32\dfrgui.exe,0"; $l.Save() } }
    # the "Defragment now" button on the Tools tab of the drive properties
    Set-Item 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\MyComputer\DefragPath' $(if($Uninstall){ '%systemroot%\system32\dfrgui.exe' }else{ "`"$exe`"" }) -Type ExpandString
    if($Uninstall){ Remove-Item $dir -Recurse -Force -EA SilentlyContinue }
    'admin part ok' | Set-Content $Log
  }catch{ "ERROR $_" | Set-Content $Log }
  return
}
$out="$env:TEMP\win7-defrag-build"; if(-not $Uninstall){ & "$PSScriptRoot\build.ps1" -OutDir $out }
$a="-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -AdminPart -Built `"$out\DiskDefragmenter.exe`" -Log `"$Log`""; if($Uninstall){ $a+=' -Uninstall' }
Start-Process powershell.exe -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList $a; Get-Content $Log
