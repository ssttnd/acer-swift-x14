# Builds Win7Boot.efi with the compiler of Windhawk. First run Make-Assets.ps1.
param([string]$Out="$PSScriptRoot\Win7Boot.efi")
Push-Location $PSScriptRoot
try{ if((gi assets\orb.bin).Length -ne 12600000){ throw 'assets\orb.bin must hold 105 frames' }; & "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe" --target=x86_64-w64-mingw32 -O2 -x c -std=c11 -Wall -Wextra -ffreestanding -fshort-wchar -mno-red-zone -mno-stack-arg-probe -fno-stack-protector -fno-builtin -nostdlib -s '-Wl,--subsystem,efi_application' '-Wl,-e,efi_main' '-Wl,--dynamicbase' '-Wl,--no-insert-timestamp' -o $Out Win7Boot.c; if($LASTEXITCODE){ throw "clang failed ($LASTEXITCODE)" }; "built $Out $((gi $Out).Length)" } finally { Pop-Location }
