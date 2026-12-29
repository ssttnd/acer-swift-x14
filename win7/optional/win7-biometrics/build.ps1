# Builds FingerprintWizard.exe with the compiler that comes with Windhawk and puts the manifest into it.
param([Parameter(Mandatory)][string]$OutDir)
$ErrorActionPreference='Stop'; $exe=Join-Path $OutDir 'FingerprintWizard.exe'
& "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe" --target=x86_64-w64-mingw32 -O2 -std=c++20 -municode -mwindows -static -DUNICODE -D_WIN32_WINNT=0x0A00 -o $exe "$PSScriptRoot\FingerprintWizard.cpp" -lcomctl32 -lcredui -lgdiplus -lole32 -lgdi32 -luser32 -ladvapi32
if($LASTEXITCODE){ throw 'clang failed' }
Add-Type -Namespace W -Name R -MemberDefinition '[DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]public static extern IntPtr BeginUpdateResource(string f,bool d);[DllImport("kernel32",SetLastError=true)]public static extern bool UpdateResource(IntPtr h,IntPtr t,IntPtr n,ushort l,byte[] d,int c);[DllImport("kernel32",SetLastError=true)]public static extern bool EndUpdateResource(IntPtr h,bool d);'
$m=[IO.File]::ReadAllBytes("$PSScriptRoot\FingerprintWizard.manifest"); $u=[W.R]::BeginUpdateResource($exe,$false)
if(-not ([W.R]::UpdateResource($u,[IntPtr]24,[IntPtr]1,1033,$m,$m.Length) -and [W.R]::EndUpdateResource($u,$false))){ throw 'the manifest was not written' }
"built $exe"
