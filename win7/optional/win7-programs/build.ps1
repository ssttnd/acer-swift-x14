# Builds Win7Programs.exe with the .NET Framework compiler that ships with Windows.
param([Parameter(Mandatory)][string]$OutDir)
$ErrorActionPreference='Stop'; $fw="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319"; New-Item -ItemType Directory -Force $OutDir | Out-Null
$man=Join-Path $OutDir 'app.manifest'
'<?xml version="1.0" encoding="UTF-8" standalone="yes"?><assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0"><trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges><requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo><dependency><dependentAssembly><assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0" processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/></dependentAssembly></dependency><application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings><dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true</dpiAware></windowsSettings></application></assembly>' | Set-Content $man -Encoding UTF8
$refs='System.dll','System.Core.dll','System.Drawing.dll','Microsoft.CSharp.dll','System.Xaml.dll','WPF\WindowsBase.dll','WPF\PresentationCore.dll','WPF\PresentationFramework.dll','WPF\UIAutomationTypes.dll','WPF\UIAutomationProvider.dll' | % { "/r:$fw\$_" }
& "$fw\csc.exe" /nologo /optimize /target:winexe /platform:x64 "/win32manifest:$man" "/out:$OutDir\Win7Programs.exe" "/resource:$PSScriptRoot\Main.xaml,Main.xaml" $refs "$PSScriptRoot\Win7Programs.cs"
$code=$LASTEXITCODE; Remove-Item $man; if($code){ throw "csc failed ($code)" }; "built $OutDir\Win7Programs.exe"
# The pages inside the Control Panel window; without Windhawk's compiler the program keeps its own window.
$clang="$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe"
if(Test-Path $clang){
  & $clang --target=x86_64-w64-mingw32 -O2 -std=c++20 -DUNICODE -D_UNICODE -shared -static -s '-Wl,--no-insert-timestamp' -o "$OutDir\ShellPages.dll" "$PSScriptRoot\ShellPages.cpp" -lole32 -lshell32 -lshlwapi -luser32 -lgdi32 -lmsimg32 -luuid
  if($LASTEXITCODE){ throw "clang failed ($LASTEXITCODE)" }; "built $OutDir\ShellPages.dll"
}
