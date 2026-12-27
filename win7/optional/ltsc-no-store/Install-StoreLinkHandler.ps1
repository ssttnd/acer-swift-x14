#Requires -Version 5.1
<#
.SYNOPSIS
    Opens ms-windows-store: links in the browser on Windows without the Microsoft Store (LTSC).
.DESCRIPTION
    Without the Store nothing handles ms-windows-store:, so Windows falls back to OpenWith.exe,
    which crashes ("OpenWith.exe has stopped working"), e.g. when an app's "Update" button opens
    ms-windows-store://downloadsandupdates. This registers store-link-to-browser.vbs (copied to
    %LOCALAPPDATA%\Win7ify) as the handler for the current user. No admin rights needed.
.PARAMETER Uninstall
    Removes the handler.
#>
param([switch] $Uninstall)
$ErrorActionPreference = 'Stop'

$key = 'HKCU:\Software\Classes\ms-windows-store'
$dir = Join-Path $env:LOCALAPPDATA 'Win7ify'
$vbs = Join-Path $dir 'store-link-to-browser.vbs'

if ($Uninstall) {
    Remove-Item $key -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item $vbs -Force -ErrorAction SilentlyContinue
    Write-Host 'ms-windows-store: handler removed.'
    return
}

if (Get-AppxPackage -Name Microsoft.WindowsStore) {
    Write-Host 'The Microsoft Store is installed: nothing to do.'
    return
}

New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'store-link-to-browser.vbs') $vbs -Force
New-Item -Force "$key\shell\open\command" | Out-Null
Set-ItemProperty $key -Name '(default)' -Value 'URL:ms-windows-store'
Set-ItemProperty $key -Name 'URL Protocol' -Value ''
Set-ItemProperty "$key\shell\open\command" -Name '(default)' -Value "`"$env:WINDIR\System32\wscript.exe`" `"$vbs`" `"%1`""
Write-Host "ms-windows-store: links now open in the browser ($vbs)."
