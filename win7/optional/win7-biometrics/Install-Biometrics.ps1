# Installs the fingerprint wizard and its Start menu shortcut. Run as administrator. -Uninstall removes it (delete the recorded fingers in the wizard first).
# biocpl-en.dll (Windows 7's own Biometric Devices page, English) gives the fingerprint icon. It is not in the repository: put it into the folder below, or give its path with -Cpl.
param([switch]$Uninstall,[string]$Cpl)
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Biometric Devices"; $exe="$dir\FingerprintWizard.exe"; $lnk="$env:ProgramData\Microsoft\Windows\Start Menu\Programs\Accessories\System Tools\Biometric Devices.lnk"
$old="$dir\BiometricDevices.exe"; if(Test-Path $old){ & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\ngen.exe" uninstall $old /nologo | Out-Null; Remove-Item $old } # the first version of the window
# Windows 7's own Biometric Devices page in the Control Panel; its "Manage your fingerprint data" link opens the wizard. The system-wide "change settings" helper that runs elevated is not registered.
$app='{0142E4D0-FB7A-11DC-BA4A-000FFE7AB428}'; $cls='HKLM:\SOFTWARE\Classes\CLSID'; $ns="HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\ControlPanel\NameSpace\$app"; $fma='HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Control Panel\WinBio\FMA'
$parts='{0142E4D2-FB7A-11DC-BA4A-000FFE7AB428}','{0142E4D3-FB7A-11DC-BA4A-000FFE7AB428}','{52CFFDFE-A115-4164-AFB1-EAD719C52C15}','{8E35B548-F174-4C7D-81E2-8ED33126F6FD}','{CCFB7955-B4DC-42CE-893D-884D72DD6B19}','{CBC84B69-69EA-439B-B791-DF15F60333CF}'
function Set-Reg($key,$values,$expand){ if(-not (Test-Path -LiteralPath $key)){ New-Item -Path $key -Force | Out-Null }; foreach($n in $values.Keys){ $v=$values[$n]; $type=if($v -is [int]){'DWord'}elseif($expand){'ExpandString'}else{'String'}; New-ItemProperty -LiteralPath $key -Name $n -Value $v -PropertyType $type -Force | Out-Null } }
function Register-Page($cpl){
    $k="$cls\$app"; Set-Reg $k @{'(default)'="@$cpl,-1";LocalizedString="@$cpl,-1";InfoTip="@$cpl,-2";'System.ApplicationName'='Microsoft.BiometricDevices';'System.ControlPanel.Category'='2';'{305CA226-D286-468e-B848-2B2E8E697B74} 2'=2;'System.ControlPanel.EnableInSafeMode'=3;'System.Software.TasksFileUrl'="$dir\BiometricDevices-en.tasks.xml"}
    Set-Reg "$k\DefaultIcon" @{'(default)'="$cpl,-1"}; Set-Reg "$k\InProcServer32" @{'(default)'='%SystemRoot%\System32\shdocvw.dll'} $true; Set-Reg "$k\InProcServer32" @{ThreadingModel='Apartment'}
    Set-Reg "$k\Instance" @{CLSID='{328B0346-7EAF-4BBE-A479-7CB88A095F5B}'}; Set-Reg "$k\Instance\InitPropertyBag" @{ResourceDLL=$cpl;ResourceID='100'}; Set-Reg "$k\ShellFolder" @{Attributes=-1610612736;WantsParseDisplayName=''}
    foreach($c in $parts){ Set-Reg "$cls\$c\InProcServer32" @{'(default)'=$cpl;ThreadingModel='Apartment'} }; Set-Reg $fma @{Commandline="`"$exe`""}; Set-Reg $ns @{'(default)'='Biometric Devices'}
}
function Unregister-Page { Remove-Item $ns,$fma -EA SilentlyContinue; foreach($c in $parts){ Remove-Item -LiteralPath "$cls\$c" -Recurse -EA SilentlyContinue }; $k="$cls\$app"; foreach($s in 'DefaultIcon','InProcServer32','Instance','ShellFolder'){ Remove-Item -LiteralPath "$k\$s" -Recurse -EA SilentlyContinue }; foreach($n in '(default)','LocalizedString','InfoTip','System.ApplicationName','{305CA226-D286-468e-B848-2B2E8E697B74} 2','System.ControlPanel.EnableInSafeMode','System.Software.TasksFileUrl'){ Remove-ItemProperty -LiteralPath $k -Name $n -EA SilentlyContinue } } # Windows 10's own Category value stays
if($Uninstall){ Unregister-Page; Remove-Item $lnk -EA SilentlyContinue; Remove-Item $exe -EA SilentlyContinue; 'removed'; return }
New-Item -ItemType Directory -Force $dir | Out-Null; if($Cpl){ Copy-Item $Cpl "$dir\biocpl-en.dll" -Force }; if(-not (Test-Path "$dir\biocpl-en.dll")){ Write-Warning 'biocpl-en.dll is missing: the wizard will have no fingerprint icon' }
& "$PSScriptRoot\build.ps1" -OutDir $dir
$l=(New-Object -ComObject WScript.Shell).CreateShortcut($lnk); $l.TargetPath=$exe; $l.IconLocation="$dir\biocpl-en.dll,0"; $l.Description='Record fingerprints to log on to Windows'; $l.Save()
if(Test-Path "$dir\biocpl-en.dll"){ Register-Page "$dir\biocpl-en.dll" }; 'installed'
