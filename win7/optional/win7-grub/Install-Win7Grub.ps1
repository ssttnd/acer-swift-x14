# Installs GRUB with the Windows 7 skin as the LAST line of the BIOS boot menu; the other lines stay as they are. Install win7-boot first.
# -Grub: the unpacked grub-2.12-for-windows folder from ftp.gnu.org. Run as administrator. -Remove takes the line and the files away.
param([string]$Grub, [switch]$Remove, [string]$Backup = "$env:USERPROFILE\Win7Tools\win7-originals\boot")
$ErrorActionPreference = 'Stop'
$name = 'GRUB Windows 7 skin (test)'
$path = '\EFI\Win7Grub\grubx64.efi'
$esp = (Get-Partition | ? { $_.GptType -eq '{c12a7328-f81f-11d2-ba4b-00a0c93ec93b}' } | select -First 1).AccessPaths | ? { $_ -like '\\?\*' } | select -First 1
if (-not $esp) { throw 'EFI partition not found' }
$dir = "${esp}EFI\Win7Grub"
$boot = "${esp}EFI\Win7Boot"

function Get-EntryId($p) {
    $id = $null
    foreach ($l in (bcdedit /enum firmware)) {
        if ($l -match '^identifier\s+(\{.+\})') { $id = $Matches[1] } elseif ($l -match '^path\s+(.+)$' -and $Matches[1].Trim() -eq $p) { $id }
    }
}
function Get-Order {
    $on = $false
    foreach ($l in (bcdedit /enum '{fwbootmgr}')) {
        if ($l -match '^displayorder\s+(\{.+\})') { $on = $true; $Matches[1] } elseif ($on -and $l -match '^\s+(\{.+\})') { $Matches[1] } else { $on = $false }
    }
}

New-Item -ItemType Directory -Force $Backup | Out-Null
bcdedit /export "$Backup\BCD-$(Get-Date -Format yyyyMMdd-HHmmss)" | Out-Null
if ($LASTEXITCODE) { throw 'backup failed' }
$mine = @(Get-EntryId $path)
$before = @(Get-Order | ? { $_ -notin $mine })
if ($Remove) {
    foreach ($i in $mine) { bcdedit /delete $i | Out-Null }
    if ([IO.Directory]::Exists($dir)) { [IO.Directory]::Delete($dir, $true) }
    'removed'; return
}
if (-not [IO.File]::Exists("$boot\Win7Boot.efi")) { throw 'install win7-boot first' }

# GRUB cannot pass on the id of our Windows entry, so a copy of it from the firmware's own list goes into a file for Win7Boot.efi
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public static class FwVar {
    [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] static extern uint GetFirmwareEnvironmentVariableW(string n, string g, byte[] b, uint s);
    [DllImport("ntdll")] static extern int RtlAdjustPrivilege(int p, bool e, bool t, out bool o);
    public static byte[] Options(string description) {
        bool o; RtlAdjustPrivilege(22, true, false, out o); var b = new byte[4096];
        for (int i = 0; i < 0x100; i++) {
            int n = (int)GetFirmwareEnvironmentVariableW("Boot" + i.ToString("X4"), "{8be4df61-93ca-11d2-aa0d-00e098032b8c}", b, 4096); if (n < 8) continue;
            int e = 6; while (BitConverter.ToUInt16(b, e) != 0) e += 2;
            if (Encoding.Unicode.GetString(b, 6, e - 6) != description) continue;
            int s = e + 2 + BitConverter.ToUInt16(b, 4); var r = new byte[n - s]; Array.Copy(b, s, r, 0, r.Length); return r;
        }
        return null;
    }
}
"@
$opt = [FwVar]::Options('Windows 7 Boot (test)')
$id = "$(Get-EntryId '\EFI\Win7Boot\Win7Boot.efi')"
if (-not $opt -or -not $id -or -not ([Text.Encoding]::ASCII.GetString($opt) -replace '[^\x20-\x7e]', '').Contains($id)) { throw 'the id of the Windows entry was not found' }

$tmp = Join-Path $env:TEMP "win7grub-$PID"
New-Item -ItemType Directory $tmp | Out-Null
[IO.File]::WriteAllText("$tmp\early.cfg", "search --no-floppy --file /EFI/Win7Grub/grub.cfg --set=root`nset prefix=(`$root)/EFI/Win7Grub`nconfigfile `$prefix/grub.cfg`n")
& "$Grub\grub-mkimage.exe" -d "$Grub\x86_64-efi" -O x86_64-efi -p /EFI/Win7Grub -c "$tmp\early.cfg" -o "$tmp\grubx64.efi" part_gpt fat search search_fs_file configfile normal all_video efi_gop gfxterm gfxmenu png chain efifwsetup font echo test boot minicmd ls
if ($LASTEXITCODE) { throw 'grub-mkimage failed' }
[IO.Directory]::CreateDirectory("$dir\theme") | Out-Null
[IO.File]::Copy("$tmp\grubx64.efi", "$dir\grubx64.efi", $true)
[IO.File]::Copy("$PSScriptRoot\grub.cfg", "$dir\grub.cfg", $true)
gci "$PSScriptRoot\theme" -File | % { [IO.File]::Copy($_.FullName, "$dir\theme\$($_.Name)", $true) }
[IO.File]::WriteAllBytes("$boot\options.bin", $opt)

if (-not $mine) {
    $n = [regex]::Match((bcdedit /copy '{bootmgr}' /d $name | Out-String), '\{[0-9a-fA-F-]{36}\}').Value
    if (-not $n) { throw 'could not create the entry' }
    bcdedit /set $n path $path | Out-Null
    if ($LASTEXITCODE) { bcdedit /delete $n | Out-Null; throw 'could not set the path' }
    bcdedit /set '{fwbootmgr}' displayorder $n /addlast | Out-Null
    $mine = @($n)
}
$after = @(Get-Order | ? { $_ -notin $mine })
"entry $mine, settings id $($opt.Length) bytes"
"other lines unchanged: $(($before -join ' ') -eq ($after -join ' '))"
