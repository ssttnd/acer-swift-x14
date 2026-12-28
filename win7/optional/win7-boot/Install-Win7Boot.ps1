# Puts Win7Boot.efi on the EFI partition and adds it as the LAST line of the BIOS boot menu (-Default: the first, so it starts by itself). Nothing else in the boot settings changes. Run as administrator.
param([switch]$Remove, [switch]$Default,[string]$Backup="$env:USERPROFILE\Win7Tools\win7-originals\boot")
$ErrorActionPreference='Stop'; $name='Windows 7 Boot (test)'; $path='\EFI\Win7Boot\Win7Boot.efi'
if((bcdedit /enum '{bootmgr}' | Out-String) -notmatch 'bootmgfw\.efi'){ throw 'Windows Boot Manager does not look normal, nothing changed' }
if(-not $Remove -and (Confirm-SecureBootUEFI)){ throw 'Secure Boot is on: this unsigned program would not start' }
$esp=(Get-Partition | ? { $_.GptType -eq '{c12a7328-f81f-11d2-ba4b-00a0c93ec93b}' } | select -First 1).AccessPaths | ? { $_ -like '\\?\*' } | select -First 1
if(-not $esp){ throw 'EFI partition not found' }
$dir="${esp}EFI\Win7Boot"
function Get-Order{ $on=$false; foreach($l in (bcdedit /enum '{fwbootmgr}')){ if($l -match '^displayorder\s+(\{.+\})'){ $on=$true; $Matches[1] } elseif($on -and $l -match '^\s+(\{.+\})'){ $Matches[1] } else { $on=$false } } }
function Get-Mine{ $id=$null; foreach($l in (bcdedit /enum firmware)){ if($l -match '^identifier\s+(\{.+\})'){ $id=$Matches[1] } elseif($l -match '^path\s+(.+)$' -and $Matches[1].Trim() -eq $path){ $id } } }
New-Item -ItemType Directory -Force $Backup | Out-Null; $stamp=Get-Date -Format yyyyMMdd-HHmmss
bcdedit /export "$Backup\BCD-$stamp" | Out-Null; if($LASTEXITCODE){ throw 'backup failed' }; bcdedit /enum all | Out-File "$Backup\entries-$stamp.txt" -Encoding utf8
$before=@(Get-Order); $mine=@(Get-Mine)
if($Remove){ foreach($i in $mine){ $own=[regex]::Match((bcdedit /enum $i /v | Out-String),'(?m)^default\s+(\{.+?\})').Groups[1].Value; if($own -and (bcdedit /enum $own | Out-String) -match 'Windows 7 boot screen'){ bcdedit /delete $own | Out-Null }; bcdedit /delete $i | Out-Null }; if([IO.Directory]::Exists($dir)){ [IO.Directory]::Delete($dir,$true) }; 'removed'; return }
[IO.Directory]::CreateDirectory($dir) | Out-Null; [IO.File]::Copy("$PSScriptRoot\Win7Boot.efi","$dir\Win7Boot.efi",$true)
if(-not $mine){
  $id=[regex]::Match((bcdedit /copy '{bootmgr}' /d $name | Out-String),'\{[0-9a-fA-F-]{36}\}').Value; if(-not $id){ throw 'could not create the entry' }
  bcdedit /set $id path $path | Out-Null; if($LASTEXITCODE){ bcdedit /delete $id | Out-Null; throw 'could not set the path' }
  bcdedit /set '{fwbootmgr}' displayorder $id /addlast | Out-Null; $mine=@($id)
}
# Windows gets its own boot entry for this line only: a copy of the usual one.
$osName='Windows 10 (Windows 7 boot screen)'; $boot="$mine"
$usual=[regex]::Match((bcdedit /enum '{bootmgr}' /v | Out-String),'(?m)^default\s+(\{.+?\})').Groups[1].Value; if(-not $usual){ throw 'usual Windows entry not found' }
$own=[regex]::Match((bcdedit /enum $boot /v | Out-String),'(?m)^default\s+(\{.+?\})').Groups[1].Value
if(-not $own -or $own -eq $usual){
  $own=[regex]::Match((bcdedit /copy $usual /d $osName | Out-String),'\{[0-9a-fA-F-]{36}\}').Value; if(-not $own){ throw 'could not copy the Windows entry' }
  bcdedit /set '{bootmgr}' default $usual | Out-Null; bcdedit /displayorder $own /remove | Out-Null   # no second line in the usual boot menu
  bcdedit /set $boot default $own | Out-Null; bcdedit /set $boot displayorder $own | Out-Null; bcdedit /set $boot timeout 0 | Out-Null
}
# "bootux disabled" and the switches for logo, text and fade did not hide the logo: take them back.
# Win7Boot.efi hides the logo itself.
foreach($c in 'bootux','custom:16000067','custom:16000068','custom:1600006a'){ bcdedit /deletevalue $own $c 2>&1 | Out-Null }
foreach($c in '16000067','16000068','16000069','1600006a'){ bcdedit /deletevalue $boot "custom:$c" 2>&1 | Out-Null }
$global:LASTEXITCODE=0
"own Windows entry $own, usual $usual"
if($Default){ bcdedit /set "{fwbootmgr}" displayorder $mine[0] /addfirst | Out-Null; if($LASTEXITCODE){ throw "could not put the line first" } }
$after=@(Get-Order); "entry $mine"; "before: $before"; "after:  $after"
if((@($after | ? { $_ -notin $mine }) -join ' ') -ne (@($before | ? { $_ -notin $mine }) -join ' ')){ Write-Warning 'the order of the other entries changed, compare with the backup' } else { 'the other entries are as before' }
