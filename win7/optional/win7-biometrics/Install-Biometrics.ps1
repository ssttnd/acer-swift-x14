# Installs the fingerprint wizard and its Start menu shortcut. Run as administrator. -Uninstall removes it (delete the recorded fingers in the wizard first).
# biocpl-en.dll (Windows 7's own Biometric Devices page, English) gives the fingerprint icon. It is not in the repository: put it into the folder below, or give its path with -Cpl.
param([switch]$Uninstall,[string]$Cpl)
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Biometric Devices"; $exe="$dir\FingerprintWizard.exe"; $lnk="$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Accessories\System Tools\Biometric Devices.lnk"
$old="$dir\BiometricDevices.exe"; if(Test-Path $old){ & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\ngen.exe" uninstall $old /nologo | Out-Null; Remove-Item $old } # the first version of the window
if($Uninstall){ Remove-Item $lnk -EA SilentlyContinue; Remove-Item $exe -EA SilentlyContinue; 'removed'; return }
New-Item -ItemType Directory -Force $dir | Out-Null; if($Cpl){ Copy-Item $Cpl "$dir\biocpl-en.dll" -Force }; if(-not (Test-Path "$dir\biocpl-en.dll")){ Write-Warning 'biocpl-en.dll is missing: the wizard will have no fingerprint icon' }
& "$PSScriptRoot\build.ps1" -OutDir $dir
$l=(New-Object -ComObject WScript.Shell).CreateShortcut($lnk); $l.TargetPath=$exe; $l.IconLocation="$dir\biocpl-en.dll,0"; $l.Description='Record fingerprints to log on to Windows'; $l.Save(); 'installed'
