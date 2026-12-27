#Requires -Version 5.1
<#
.SYNOPSIS
    Shows Windows 10 toast notifications as Windows 7 tray balloons (Win7 explorer.exe has no toast host).
    Compiles ToastBalloons.cs with the built-in .NET 4 compiler, copies it to %USERPROFILE%\Win7Tools\ToastBalloons,
    adds it to HKCU Run and starts it. No admin rights needed.
.PARAMETER Uninstall
    Stops it and removes the autostart entry and the folder.
#>
param([switch]$Uninstall)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $env:USERPROFILE 'Win7Tools\ToastBalloons'
$exe = Join-Path $dir 'ToastBalloons.exe'
$run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

Get-Process ToastBalloons -ErrorAction SilentlyContinue | Stop-Process -Force
if ($Uninstall) {
    Remove-ItemProperty $run -Name ToastBalloons -ErrorAction SilentlyContinue
    Start-Sleep 1; Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    'ToastBalloons removed.'; return
}

New-Item -ItemType Directory -Force $dir | Out-Null
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $csc /nologo /target:winexe /optimize /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Xml.dll `
    "/out:$exe" (Join-Path $PSScriptRoot 'ToastBalloons.cs')
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }

Set-ItemProperty $run -Name ToastBalloons -Value "`"$exe`""
Start-Process $exe
"ToastBalloons installed: $exe"
