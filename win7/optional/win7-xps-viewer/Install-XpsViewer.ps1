# Makes XPS Viewer open documents on Classic 7. Run as administrator. -Uninstall puts the links back.
# Classic 7 replaces the 64-bit viewer and the English text of both with Windows 7 files; the 64-bit one needs XpsSvcs.dll,
# which Windows 10 doesn't have. The 32-bit viewer is still Microsoft's own: it gets a matching text file and its own folder.
param([switch]$Uninstall)
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\XPS Viewer"; $exe="$dir\xpsrchvw.exe"
$cmd='HKLM:\SOFTWARE\Classes\Windows.XPSReachViewer\shell\open\command'; $lnk=Get-ChildItem "$env:ProgramData\Microsoft\Windows\Start Menu\Programs" -Recurse -Filter 'XPS Viewer.lnk' | Select-Object -First 1
function Set-Links($target,$command){
  Set-Item $cmd $command -Type ExpandString
  $w=New-Object -ComObject WScript.Shell; $p=if($lnk){$lnk.FullName}else{"$env:ProgramData\Microsoft\Windows\Start Menu\Programs\XPS Viewer.lnk"}; $l=$w.CreateShortcut($p); $l.TargetPath=$target; $l.IconLocation="$target,0"; $l.Save()
}
if($Uninstall){ Set-Links "$env:WINDIR\System32\xpsrchvw.exe" '%SystemRoot%\System32\xpsrchvw.exe "%1" %*'; Remove-Item $dir -Recurse -Force -EA SilentlyContinue; 'removed'; return }
$src="$env:WINDIR\SysWOW64\xpsrchvw.exe"
if(-not (Test-Path $src)){ throw 'Install the component first: Add-WindowsCapability -Online -Name XPS.Viewer~~~~0.0.1.0' }
if((Get-Item $src).VersionInfo.FileVersion -notlike '10.*'){ throw 'The 32-bit viewer is not the Windows 10 one.' }
$gb=Get-ChildItem "$env:WINDIR\WinSxS" -Directory -Filter 'wow64_*achviewer.resources*_en-gb_*' | ForEach-Object { "$($_.FullName)\xpsrchvw.exe.mui" } | Where-Object { Test-Path $_ } | Select-Object -Last 1
if(-not $gb){ throw 'The English (United Kingdom) text of XPS Viewer was not found in WinSxS.' }
# The same text marked as en-US: language numbers in the resource tree and the name in the MUI record.
$b=[IO.File]::ReadAllBytes($gb); $pe=[BitConverter]::ToInt32($b,60); $o=$pe+24+[BitConverter]::ToUInt16($b,$pe+20)
for($i=0;$i -lt [BitConverter]::ToUInt16($b,$pe+6);$i++){ $q=$o+40*$i; if([Text.Encoding]::ASCII.GetString($b,$q,5) -eq '.rsrc'){ $base=[BitConverter]::ToInt32($b,$q+20) } }
function Set-Lang($off,$lvl){ $k=[BitConverter]::ToUInt16($b,$off+12)+[BitConverter]::ToUInt16($b,$off+14)
  for($i=0;$i -lt $k;$i++){ $e=$off+16+8*$i; $p=[BitConverter]::ToUInt32($b,$e+4)
    if($lvl -eq 2){ if([BitConverter]::ToUInt32($b,$e) -eq 0x809){ $b[$e]=9; $b[$e+1]=4 } } elseif($p -band 0x80000000L){ Set-Lang ($base+[int]($p -band 0x7fffffff)) ($lvl+1) } } }
Set-Lang $base 0
$from=[Text.Encoding]::Unicode.GetBytes('en-GB'); $to=[Text.Encoding]::Unicode.GetBytes('en-US')
for($i=$base;$i -lt $b.Length-10;$i+=2){ $same=$true; for($j=0;$j -lt 10;$j++){ if($b[$i+$j] -ne $from[$j]){ $same=$false; break } }; if($same){ [Array]::Copy($to,0,$b,$i,10) } }
New-Item -ItemType Directory -Force "$dir\en-US" | Out-Null; Copy-Item $src $exe -Force; Copy-Item "$env:WINDIR\SysWOW64\xpsrchvw.xml" $dir -Force -EA SilentlyContinue
[IO.File]::WriteAllBytes("$dir\en-US\xpsrchvw.exe.mui",$b); Set-Links $exe "`"$exe`" `"%1`" %*"; 'installed'
