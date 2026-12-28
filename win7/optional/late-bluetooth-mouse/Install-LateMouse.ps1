# A paired Bluetooth LE mouse that is switched off can hold the start of Windows for up to 17 seconds (Kernel-PnP events 902 and 903).
# This makes Windows skip the mouse while it starts and switches it on after the start and after sign-in. The pairing stays.
# Run as administrator. -Remove brings the usual behaviour back.
param([string]$Address = 'DCA65BA9F9E8', [switch]$Remove)
$ErrorActionPreference = 'Stop'
$name = 'Late Bluetooth Mouse'
$dir = "$env:ProgramFiles\LateBluetoothMouse"
$find = { param($a) Get-PnpDevice -Class HIDClass -EA 0 | ? { $_.InstanceId -like 'BTHLEDEVICE\{00001812-*' -and $_.InstanceId -like "*$a*" } }

if ($Remove) {
    if (Get-ScheduledTask $name -EA 0) { Unregister-ScheduledTask $name -Confirm:$false }
    & $find $Address | % { Enable-PnpDevice -InstanceId $_.InstanceId -Confirm:$false }   # also clears the mark
    if (Test-Path $dir) { Remove-Item -LiteralPath $dir -Recurse }
    'removed, the mouse starts with Windows again'; return
}
if (-not (& $find $Address)) { throw "no Bluetooth LE mouse or keyboard with the address $Address" }

New-Item -ItemType Directory -Force $dir | Out-Null
@'
param([string]$Address)
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class DevFlag {
    [StructLayout(LayoutKind.Sequential)] struct Info { public int size; public Guid cls; public uint inst; public IntPtr res; }
    [DllImport("setupapi", SetLastError = true)] static extern IntPtr SetupDiCreateDeviceInfoList(IntPtr g, IntPtr w);
    [DllImport("setupapi", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool SetupDiOpenDeviceInfoW(IntPtr s, string id, IntPtr w, uint f, ref Info i);
    [DllImport("setupapi", SetLastError = true)] static extern bool SetupDiSetDeviceRegistryPropertyW(IntPtr s, ref Info i, uint p, byte[] b, uint n);
    [DllImport("setupapi")] static extern bool SetupDiDestroyDeviceInfoList(IntPtr s);
    // CONFIGFLAG_DISABLED is read when the device starts next time; the running device is not touched
    public static int SkipNextStart(string id) {
        IntPtr s = SetupDiCreateDeviceInfoList(IntPtr.Zero, IntPtr.Zero); var i = new Info(); i.size = Marshal.SizeOf(typeof(Info));
        bool ok = SetupDiOpenDeviceInfoW(s, id, IntPtr.Zero, 0, ref i) && SetupDiSetDeviceRegistryPropertyW(s, ref i, 10, BitConverter.GetBytes(1), 4);
        int e = ok ? 0 : Marshal.GetLastWin32Error(); SetupDiDestroyDeviceInfoList(s); return e;
    }
}
"@
Get-PnpDevice -Class HIDClass -EA 0 | ? { $_.InstanceId -like 'BTHLEDEVICE\{00001812-*' -and $_.InstanceId -like "*$Address*" } | % {
    if ($_.Problem -eq 'CM_PROB_DISABLED') { Enable-PnpDevice -InstanceId $_.InstanceId -Confirm:$false }
    "$(Get-Date) $($_.InstanceId) mark: $([DevFlag]::SkipNextStart($_.InstanceId))" | Set-Content "$PSScriptRoot\last.txt"
}
'@ | Set-Content "$dir\late.ps1" -Encoding utf8

$action = New-ScheduledTaskAction -Execute powershell.exe -Argument "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$dir\late.ps1`" -Address $Address"
$start = New-ScheduledTaskTrigger -AtStartup; $start.Delay = 'PT30S'
$logon = New-ScheduledTaskTrigger -AtLogOn; $logon.Delay = 'PT5S'
$set = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit (New-TimeSpan -Minutes 5)
Register-ScheduledTask $name -Action $action -Trigger $start, $logon -Settings $set -User SYSTEM -RunLevel Highest -Force | Out-Null
"task '$name' is ready"
