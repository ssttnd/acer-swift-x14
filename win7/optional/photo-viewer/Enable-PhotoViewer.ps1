#Requires -Version 5.1
<#
.SYNOPSIS
    Registers Windows Photo Viewer for common image types, as in Windows 7.
.DESCRIPTION
    Windows 10 still ships Photo Viewer (PhotoViewer.dll) but registers it for TIFF only.
    This adds its file types (jpg, png, gif, bmp, ...) so it appears in "Open with" and in
    Default Programs, where it can be made the default ("Set this program as default").
    Windows does not let scripts change the default app itself (UserChoice is hash-protected).
    Needs an elevated PowerShell (writes HKLM). Undo: -Uninstall.
#>
param([switch] $Uninstall)
$ErrorActionPreference = 'Stop'
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) { throw 'Run this script from an elevated PowerShell.' }

$types = [ordered]@{
    Bitmap = '.bmp', '.dib'
    Gif    = '.gif'
    Jpeg   = '.jpg', '.jpe', '.jpeg', '.jfif'
    Png    = '.png'
    Wdp    = '.wdp', '.jxr'
    Ico    = '.ico'
}
$assoc = 'HKLM:\SOFTWARE\Microsoft\Windows Photo Viewer\Capabilities\FileAssociations'
$cls   = 'HKLM:\SOFTWARE\Classes'

if ($Uninstall) {
    foreach ($t in $types.Keys) {
        Remove-Item "$cls\PhotoViewer.FileAssoc.$t" -Recurse -Force -ErrorAction SilentlyContinue
        foreach ($e in $types[$t]) { Remove-ItemProperty $assoc -Name $e -ErrorAction SilentlyContinue }
    }
    Write-Host 'Photo Viewer associations removed (TIFF left as Windows ships it).'
    return
}

$cmd = '%SystemRoot%\System32\rundll32.exe "%ProgramFiles%\Windows Photo Viewer\PhotoViewer.dll", ImageView_Fullscreen %1'
foreach ($t in $types.Keys) {
    $k = "$cls\PhotoViewer.FileAssoc.$t"
    New-Item "$k\shell\open\command" -Force | Out-Null
    New-Item "$k\shell\open\DropTarget" -Force | Out-Null
    New-Item "$k\DefaultIcon" -Force | Out-Null
    Set-ItemProperty $k -Name ImageOptionFlags -Value 1 -Type DWord
    Set-ItemProperty $k -Name FriendlyTypeName -Value '@%ProgramFiles%\Windows Photo Viewer\PhotoViewer.dll,-3057' -Type ExpandString
    Set-ItemProperty "$k\DefaultIcon" -Name '(default)' -Value '%SystemRoot%\System32\imageres.dll,-72' -Type ExpandString
    Set-ItemProperty "$k\shell\open" -Name MuiVerb -Value '@%ProgramFiles%\Windows Photo Viewer\photoviewer.dll,-3043' -Type ExpandString
    Set-ItemProperty "$k\shell\open\command" -Name '(default)' -Value $cmd -Type ExpandString
    Set-ItemProperty "$k\shell\open\DropTarget" -Name Clsid -Value '{FFE2A43C-56B9-4bf5-9A79-CC6D4285608A}'
    foreach ($e in $types[$t]) {
        Set-ItemProperty $assoc -Name $e -Value "PhotoViewer.FileAssoc.$t"
        $ow = "$cls\$e\OpenWithProgids"
        if (-not (Test-Path $ow)) { New-Item $ow -Force | Out-Null }
        Set-ItemProperty $ow -Name "PhotoViewer.FileAssoc.$t" -Value ([byte[]]@()) -Type Binary
    }
}
Write-Host 'Windows Photo Viewer registered for bmp/gif/jpg/png/wdp/ico.'
Write-Host 'Make it the default: Control Panel > Default Programs > Set your default programs > Windows Photo Viewer.'
