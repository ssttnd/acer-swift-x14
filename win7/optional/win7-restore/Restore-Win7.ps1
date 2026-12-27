param([switch]$DryRun,[string]$Exclude)
# Puts the Windows 7 files back after a Windows update. Log: restore.log next to this script.
$here=Split-Path -Parent $MyInvocation.MyCommand.Path; $log="$here\restore.log"
function Say($t){ $t; $t | Add-Content $log }
"=== $(Get-Date) dry=$DryRun" | Set-Content $log
$rows=@(Import-Csv "$here\manifest.csv"); if($Exclude){ $rows=@($rows | ? { $_.Dst -notmatch $Exclude }) }
$admin=([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole('Administrators')
if(-not $DryRun -and -not $admin){ Say 'Run as administrator.'; exit 1 }
if(-not $DryRun -and (Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Component Based Servicing\RebootPending')){ Say 'An update is waiting for a restart. Restart first.'; exit 2 }
$ubr=(Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion').UBR; Say "build 19044.$ubr"
Add-Type -Namespace W -Name K -MemberDefinition '[DllImport("kernel32.dll",SetLastError=true,CharSet=CharSet.Unicode)] public static extern bool MoveFileEx(string a,string b,int f);'
$old="C:\Win7RestoreOld\$(Get-Date -f yyyyMMdd-HHmmss)"; $ok=0;$same=0;$late=0;$bad=0;$todo=0
foreach($g in $rows | group { Split-Path $_.Dst }){
  $dir=$g.Name; $acl=$null
  if(-not $DryRun){
    $probe="$dir\w7probe.tmp"
    try{ [IO.File]::WriteAllText($probe,'x'); Remove-Item -LiteralPath $probe -Force }catch{
      $acl="$here\dir-acl.txt"; & icacls $dir /save $acl | Out-Null
      $owner=(Get-Acl $dir).Owner
      & takeown /f $dir /a | Out-Null; & icacls $dir /grant '*S-1-5-32-544:F' | Out-Null } }
  try{ foreach($r in $g.Group){
    try{
      if((Get-FileHash -LiteralPath $r.Src -EA Stop).Hash -ne $r.Sha){ throw 'saved copy is damaged' }
      $have=Test-Path -LiteralPath $r.Dst
      if($have -and (Get-FileHash -LiteralPath $r.Dst -EA Stop).Hash -eq $r.Sha){ $same++; continue }
      if($DryRun){ $todo++; continue }
      $new="$($r.Dst).w7new"; Copy-Item -LiteralPath $r.Src $new -Force -EA Stop
      if((Get-FileHash -LiteralPath $new).Hash -ne $r.Sha){ throw 'copy mismatch' }
      if($have){
        $fa="$here\file-acl.txt"; & icacls $r.Dst /save $fa | Out-Null
        & takeown /f $r.Dst /a | Out-Null; & icacls $r.Dst /grant '*S-1-5-32-544:F' '*S-1-5-18:F' | Out-Null
        $bak=Join-Path $old $r.Dst.Substring(3); New-Item -ItemType Directory -Force (Split-Path $bak) | Out-Null
        $moved=$false; try{ [IO.File]::Move($r.Dst,$bak); $moved=$true }catch{}
        if(-not $moved){ Copy-Item -LiteralPath $r.Dst $bak -Force -EA Stop
          if([W.K]::MoveFileEx($new,$r.Dst,5)){ $late++; Say "after restart: $($r.Dst)"; continue } else { throw 'file is locked' } }
        try{ [IO.File]::Move($new,$r.Dst) }catch{ [IO.File]::Move($bak,$r.Dst); throw }
        & icacls $r.Dst /setowner 'NT SERVICE\TrustedInstaller' | Out-Null; & icacls $dir /restore $fa | Out-Null
      } else { [IO.File]::Move($new,$r.Dst) }
      if((Get-FileHash -LiteralPath $r.Dst).Hash -ne $r.Sha){ throw 'mismatch after replace' }; $ok++
    }catch{ $bad++; Say "FAILED $($r.Dst): $($_.Exception.Message)"; Remove-Item -LiteralPath "$($r.Dst).w7new" -Force -EA SilentlyContinue }
  } } finally { if($acl){ & icacls $dir /setowner $owner | Out-Null; & icacls (Split-Path $dir) /restore $acl | Out-Null } }
}
Say "total=$($rows.Count) restored=$ok already=$same after-restart=$late to-restore=$todo failed=$bad"
