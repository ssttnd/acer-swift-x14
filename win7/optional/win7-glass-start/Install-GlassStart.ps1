# Starts OpenGlass (Windows 7 glass) after dwm.exe is ready, and again if dwm.exe ever crashes. Run as administrator.
# -Remove puts the usual automatic start of OpenGlass back.
param([switch]$Remove)
$ErrorActionPreference = 'Stop'
$name = 'OpenGlass Start'; $svc = 'OpenGlassHost'; $dir = "$env:ProgramFiles\OpenGlassStart"
if (-not (Get-Service $svc -EA 0)) { throw 'OpenGlass is not installed' }
if ($Remove) {
    Set-Service $svc -StartupType Automatic
    $name, "$name (after a crash)" | % { if (Get-ScheduledTask $_ -EA 0) { Stop-ScheduledTask $_; Unregister-ScheduledTask $_ -Confirm:$false } }
    'GlassStart.exe', 'last.log' | % { if (Test-Path "$dir\$_") { Remove-Item -LiteralPath "$dir\$_" } }
    if ((Test-Path $dir) -and -not (Get-ChildItem $dir)) { Remove-Item -LiteralPath $dir }
    'removed, OpenGlass starts by itself again'; return
}
New-Item -ItemType Directory -Force $dir | Out-Null
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /r:System.ServiceProcess.dll "/out:$dir\GlassStart.exe" "$PSScriptRoot\GlassStart.cs"
if ($LASTEXITCODE) { throw 'compile failed' }
$query = [Security.SecurityElement]::Escape("<QueryList><Query Id='0' Path='System'><Select Path='System'>*[System[Provider[@Name='Application Popup'] and EventID=26] and EventData[Data='OpenGlass Incompatibility issue']]</Select></Query></QueryList>")
$exe = [Security.SecurityElement]::Escape("$dir\GlassStart.exe")
$common = '<MultipleInstancesPolicy>Queue</MultipleInstancesPolicy><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries><ExecutionTimeLimit>PT10M</ExecutionTimeLimit><Priority>4</Priority>'
function Register-Glass($n, $trigger, $arg) {
    Register-ScheduledTask $n -Force -Xml "<?xml version='1.0' encoding='UTF-16'?><Task version='1.2' xmlns='http://schemas.microsoft.com/windows/2004/02/mit/task'><Triggers>$trigger</Triggers><Principals><Principal id='A'><UserId>S-1-5-18</UserId><RunLevel>HighestAvailable</RunLevel></Principal></Principals><Settings>$common</Settings><Actions Context='A'><Exec><Command>$exe</Command><Arguments>$arg</Arguments></Exec></Actions></Task>" | Out-Null
}
Register-Glass $name '<BootTrigger/>' '/boot'
Register-Glass "$name (after a crash)" "<EventTrigger><Subscription>$query</Subscription></EventTrigger>" '/again'
Set-Service $svc -StartupType Manual   # only now: the tasks are in place
"installed; $svc starts $((Get-CimInstance Win32_Service -Filter "Name='$svc'").StartMode)"
