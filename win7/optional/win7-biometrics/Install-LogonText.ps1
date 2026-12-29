# Fingerprint messages of the sign-in screen in the words of Windows 7 (biocredprov.dll.mui 6.1.7600, English). Run as administrator; needs win7-restore. -Undo puts the original file back.
# The file of this Windows is kept and only its texts are changed: both versions number them the same way. Texts that Windows 7 did not have (PIN, "Hello") stay.
param([switch]$Undo)
$ErrorActionPreference='Stop'; $dst="$env:WINDIR\System32\en-US\BioCredProv.dll.mui"; $r="$env:ProgramFiles\Win7Restore"; $keep="$env:USERPROFILE\Win7Tools\win7-originals\biometrics"; $orig="$keep\BioCredProv.dll.mui"
$text=@{
1='Fingerprint'; 2='Scan an enrolled finger on the fingerprint reader to log on.'; 3='Scan an enrolled finger on the fingerprint reader to unlock.'; 5='Scan an enrolled finger on the fingerprint reader to authenticate.'
101='Windows could not log you on.'; 110='The quality of the fingerprint scan was not sufficient to determine a match.'; 111='A match for the fingerprint was not found in the fingerprint store.'
116='Fingerprint logon is not enabled on this machine.  Log on using other credentials or see your system administrator.'; 117='Fingerprint logon is not enabled for domain accounts on this machine.  Log on using other credentials or see your system administrator.'
143='Scan your fingerprint a little higher.'; 144='Scan your fingerprint a little lower.'; 145='Scan your fingerprint more to the left.'; 146='Scan your fingerprint more to the right.'; 147='Scan your fingerprint more slowly.'; 148='Scan your fingerprint more quickly.'
149='Hold your finger flat and straight when scanning your fingerprint.'; 150='Use a longer stroke when scanning your fingerprint.'; 151='The quality of the fingerprint scan was not sufficient to make a match.  Check to make sure the sensor is clean.'
152='Another user is currently logged on and must log off before you can log on to Windows.'; 153='There was a problem scanning your finger.  Try again.'; 154='An error occurred preventing the use of your fingerprint credentials.'
155='Windows could not use your fingerprint credentials because it could not contact your domain.  Try connecting to another network'; 156='Windows could not log you on because another user has locked the computer.  Press ESC, and then click "Switch User" to log on to Windows.'
159='Your fingerprints have not been enrolled for authentication.' }
$list="$r\manifest.csv"; $rows=@(Import-Csv $list | ? Dst -ne $dst)
function Swap($file){ # through the restorer: it keeps the rights and the replaced file
    $h=(Get-FileHash $file).Hash; $src="$r\files\$h"; Copy-Item $file $src -Force; $script:rows+=[pscustomobject]@{Src=$src;Dst=$dst;Sha=$h;Set='look'}; Copy-Item $list "$list.bak" -Force; $rows | Export-Csv $list -NoTypeInformation -Encoding UTF8
    & "$r\Restore-Win7.ps1" | select -Last 1; if((Get-FileHash $dst).Hash -ne $h){ throw 'the file was not replaced' } }
if($Undo){ Swap $orig; @(Import-Csv $list | ? Dst -ne $dst) | Export-Csv $list -NoTypeInformation -Encoding UTF8; 'the original texts are back'; return }
New-Item -ItemType Directory -Force $keep | Out-Null; if(-not (Test-Path $orig)){ Copy-Item $dst $orig }
Add-Type -Namespace W -Name T -MemberDefinition '[DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]public static extern IntPtr BeginUpdateResource(string f,bool d);[DllImport("kernel32",SetLastError=true)]public static extern bool UpdateResource(IntPtr h,IntPtr t,IntPtr n,ushort l,byte[] d,int c);[DllImport("kernel32",SetLastError=true)]public static extern bool EndUpdateResource(IntPtr h,bool d);[DllImport("kernel32",CharSet=CharSet.Unicode)]public static extern IntPtr LoadLibraryEx(string f,IntPtr h,uint n);[DllImport("kernel32")]public static extern bool FreeLibrary(IntPtr h);[DllImport("user32",CharSet=CharSet.Unicode)]public static extern int LoadString(IntPtr h,uint i,System.Text.StringBuilder b,int n);'
function Read-Text($file){ $h=[W.T]::LoadLibraryEx($file,[IntPtr]::Zero,0x22); $t=@{}; foreach($i in 0..4095){ $b=New-Object Text.StringBuilder 2000; if([W.T]::LoadString($h,$i,$b,2000)){ $t[$i]=$b.ToString() } }; [void][W.T]::FreeLibrary($h); $t }
$have=Read-Text $orig; $want=@{}; foreach($i in $have.Keys){ $want[$i]=if($text[$i]){ $text[$i] }else{ $have[$i] } }
# Windows refuses to change the texts of a file that has a resource of the type "MUI", so the type is called "MUJ" meanwhile
function Rename-Type($file,$from,$to){ $l=[Text.Encoding]::GetEncoding(28591); $s=$l.GetString([IO.File]::ReadAllBytes($file)); $name={ param($t) [string][char]3+[char]0+($t.ToCharArray() | % { [string]$_+[char]0 }) -replace ' ','' }; $f=& $name $from; $p=$s.IndexOf($f,[StringComparison]::Ordinal); if($p -lt 0 -or $s.IndexOf($f,$p+1,[StringComparison]::Ordinal) -ge 0){ throw "type $from not found once" }; [IO.File]::WriteAllBytes($file,$l.GetBytes($s.Remove($p,$f.Length).Insert($p,(& $name $to)))) }
$tmp="$env:TEMP\BioCredProv.dll.mui"; Copy-Item $orig $tmp -Force; Rename-Type $tmp MUI MUJ; $u=[W.T]::BeginUpdateResource($tmp,$false); if($u -eq [IntPtr]::Zero){ throw 'the copy cannot be changed' }
foreach($g in $want.Keys | group { [math]::Floor($_/16) }){ $m=New-Object IO.MemoryStream; $n=[int]$g.Name; foreach($i in 0..15){ $s=[string]$want[$n*16+$i]; $m.Write([BitConverter]::GetBytes([uint16]$s.Length),0,2); $b=[Text.Encoding]::Unicode.GetBytes($s); $m.Write($b,0,$b.Length) }
    $d=$m.ToArray(); if(-not [W.T]::UpdateResource($u,[IntPtr]6,[IntPtr]($n+1),1033,$d,$d.Length)){ throw "texts $n were not written" } }
if(-not [W.T]::EndUpdateResource($u,$false)){ throw 'the texts were not saved' }; Rename-Type $tmp MUJ MUI
$now=Read-Text $tmp; foreach($i in $want.Keys){ if($now[$i] -cne $want[$i]){ throw "text $i differs" } }; if($now.Count -ne $have.Count){ throw 'some texts are missing' }
Swap $tmp; Remove-Item $tmp; "changed $(@($have.Keys | ? { $text[$_] }).Count) texts of $($have.Count)"
