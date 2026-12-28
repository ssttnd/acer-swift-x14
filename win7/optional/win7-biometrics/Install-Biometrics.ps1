# Installs the "Biometric Devices" window and its Start menu shortcut. Run as administrator. -Uninstall removes it (fingerprints stay until deleted in the window).
param([switch]$Uninstall)
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Biometric Devices"; $exe="$dir\BiometricDevices.exe"; $lnk="$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Accessories\System Tools\Biometric Devices.lnk"; $ngen="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\ngen.exe"
if($Uninstall){ & $ngen uninstall $exe /nologo | Out-Null; Remove-Item $lnk -EA SilentlyContinue; Remove-Item $dir -Recurse -Force -EA SilentlyContinue; 'removed'; return }
& "$PSScriptRoot\build.ps1" -OutDir $dir
$l=(New-Object -ComObject WScript.Shell).CreateShortcut($lnk); $l.TargetPath=$exe; $l.Description='Record fingerprints to log on to Windows'; $l.Save()
& $ngen install $exe /nologo | Out-Null; 'installed'
