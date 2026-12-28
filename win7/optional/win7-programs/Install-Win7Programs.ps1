# Installs "Get Programs" and "Windows Update": exe to Program Files (admin), Start menu shortcuts and link handlers.
param([switch]$Uninstall,[switch]$AdminPart,[string]$Built,[string]$Log="$env:TEMP\win7-programs.log")
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Win7Programs"; $exe="$dir\Win7Programs.exe"; $sm="$env:ProgramData\Microsoft\Windows\Start Menu\Programs"
$store='HKCU:\Software\Classes\ms-windows-store'; $wu='HKCU:\Software\Classes\CLSID\{36eef7db-88ad-4e81-ad49-0e313f0c35f8}'
$gp='{6B0B2F0E-5F0C-4C57-9A3D-417E6D2C90B7}'; $cls='HKLM:\SOFTWARE\Classes\CLSID'; $wuIn="$cls\{36eef7db-88ad-4e81-ad49-0e313f0c35f8}\InProcServer32"; $ns="HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\ControlPanel\NameSpace\$gp"
if($AdminPart){
  try{
    if($Uninstall){ Set-Item $wuIn "$env:WINDIR\system32\shdocvw.dll"
      $i=New-Item "$(Split-Path $wuIn)\Instance\InitPropertyBag" -Force; Set-ItemProperty $i.PSParentPath CLSID '{328B0346-7EAF-4BBE-A479-7CB88A095F5B}'; Set-ItemProperty $i.PSPath ResourceDLL "$env:WINDIR\System32\wucltux.dll"; Set-ItemProperty $i.PSPath ResourceID -Type DWord -Value 100
      Remove-Item $ns,"$cls\$gp" -Recurse -EA SilentlyContinue
      Remove-Item $dir -Recurse -Force -EA SilentlyContinue; Remove-Item "$sm\Get Programs.lnk" -EA SilentlyContinue
      $l=(New-Object -ComObject WScript.Shell).CreateShortcut("$sm\Windows Update.lnk"); $l.TargetPath="$env:WINDIR\explorer.exe"; $l.Arguments='shell:::{36eef7db-88ad-4e81-ad49-0e313f0c35f8}'; $l.Save() } # back to the original page
    else{
      New-Item -ItemType Directory -Force $dir | Out-Null; $old="$exe.old"; Remove-Item $old -EA SilentlyContinue; if((Test-Path $exe) -and -not (Test-Path $old)){ Rename-Item $exe "Win7Programs.exe.old" } # an open window keeps the old file
      $dll="$dir\ShellPages.dll"; $new=Join-Path (Split-Path $Built) 'ShellPages.dll'
      if(Test-Path $new){ Get-ChildItem $dir -Filter 'ShellPages.dll.old*' | Remove-Item -EA SilentlyContinue; if(Test-Path $dll){ Rename-Item $dll "ShellPages.dll.old$(Get-Random)" }; Copy-Item $new $dll } # Explorer may hold the old one
      Copy-Item $Built $exe -Force; & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\ngen.exe" install $exe /nologo | Out-Null # opens in 0.6 s instead of 3
      $w=New-Object -ComObject WScript.Shell
      $links=@{Name='Get Programs';Arg='';Icon='appwiz.cpl,-1500';Text='Find and install programs from the Internet'},@{Name='Windows Update';Arg='/update';Icon='wucltux.dll,-1';Text='Check for software and driver updates'}
      foreach($s in $links){ $l=$w.CreateShortcut("$sm\$($s.Name).lnk"); $l.TargetPath=$exe; $l.Arguments=$s.Arg; $l.IconLocation="$env:WINDIR\System32\$($s.Icon)"; $l.Description=$s.Text; $l.Save() }
      if(Test-Path $dll){ # the pages inside the Control Panel window
        $k="$cls\$gp"; foreach($s in 'InProcServer32','ShellFolder','DefaultIcon'){ New-Item "$k\$s" -Force | Out-Null }
        Set-Item $k 'Get Programs'; Set-ItemProperty $k 'System.ApplicationName' 'Win7Tools.GetPrograms'; Set-ItemProperty $k 'System.ControlPanel.Category' '8'; Set-ItemProperty $k InfoTip 'Find and install programs from the Internet.'
        Set-Item "$k\DefaultIcon" "$env:WINDIR\System32\appwiz.cpl,-1500"; Set-ItemProperty "$k\ShellFolder" Attributes -Type DWord -Value 0xA0000000
        Set-Item "$k\InProcServer32" $dll; Set-ItemProperty "$k\InProcServer32" ThreadingModel Apartment
        New-Item $ns -Value 'Get Programs' -Force | Out-Null; Set-Item $wuIn $dll; Remove-Item "$(Split-Path $wuIn)\Instance" -Recurse -EA SilentlyContinue # it would win over InProcServer32
      }
    }
    'admin part ok' | Set-Content $Log
  }catch{ "ERROR $_" | Set-Content $Log }
  return
}
$out="$env:TEMP\win7-programs-build"; if(-not $Uninstall){ & "$PSScriptRoot\build.ps1" -OutDir $out }
$a="-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -AdminPart -Built `"$out\Win7Programs.exe`" -Log `"$Log`""; if($Uninstall){ $a+=' -Uninstall' }
Start-Process powershell.exe -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList $a; $r=Get-Content $Log; $r; if($r -match 'ERROR'){ return }
if($Uninstall){ Remove-Item $wu -Recurse -EA SilentlyContinue; Remove-Item $store -Recurse -EA SilentlyContinue; 'Removed. To send Store links to the browser again, run Install-StoreLinkHandler.ps1 from ltsc-no-store.'; return }
$inside=Test-Path "$dir\ShellPages.dll"; if($inside){ Remove-Item $wu -Recurse -EA SilentlyContinue } # Explorer opens the page itself
foreach($p in @(@{Key=$store;Cmd="`"$exe`" `"%1`""}; if(-not $inside){ @{Key=$wu;Cmd="`"$exe`" /update /replace"} })){ New-Item "$($p.Key)\shell\open\command" -Force | Out-Null; Set-Item "$($p.Key)\shell\open\command" $p.Cmd }
Set-Item $store 'URL:ms-windows-store'; Set-ItemProperty $store 'URL Protocol' ''; 'installed'
