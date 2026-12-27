#Requires -Version 5.1
<#
.SYNOPSIS
    Win+Shift+S -> snip of the frozen screen to the clipboard.
.DESCRIPTION
    Builds SnipHotkey.exe from SnipHotkey.cs with the .NET Framework compiler that ships with
    Windows, puts it in %LOCALAPPDATA%\Win7ify\SnipHotkey, starts it and adds it to autostart
    (HKCU Run). No admin rights needed.
.PARAMETER Uninstall
    Stops it, removes the autostart entry and the built exe.
#>
param([switch] $Uninstall)
$ErrorActionPreference = 'Stop'

$dir = Join-Path $env:LOCALAPPDATA 'Win7ify\SnipHotkey'
$exe = Join-Path $dir 'SnipHotkey.exe'
$run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

Get-Process SnipHotkey -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500

if ($Uninstall) {
    Remove-ItemProperty $run -Name SnipHotkey -ErrorAction SilentlyContinue
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host 'SnipHotkey removed.'
    return
}

$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path $csc)) { $csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe' }
if (-not (Test-Path $csc)) { throw '.NET Framework 4 compiler (csc.exe) not found.' }

New-Item -ItemType Directory -Force $dir | Out-Null
& $csc /nologo /target:winexe "/out:$exe" /r:System.Windows.Forms.dll /r:System.Drawing.dll (Join-Path $PSScriptRoot 'SnipHotkey.cs')
if ($LASTEXITCODE -ne 0) { throw "csc failed ($LASTEXITCODE)" }

Set-ItemProperty $run -Name SnipHotkey -Value "`"$exe`""
# Start it outside this console's process tree, so closing the console does not take it down.
Invoke-CimMethod Win32_Process -MethodName Create -Arguments @{ CommandLine = "`"$exe`"" } | Out-Null
Write-Host "SnipHotkey installed: $exe (autostart on). Win+Shift+S takes a snip to the clipboard."
