# Builds Flip3DComp as a program of its own and starts it at sign-in. Run as administrator. -Uninstall removes it.
param([string]$Source,[switch]$Uninstall)
$ErrorActionPreference='Stop'; $dir="$env:ProgramFiles\Flip3D"; $exe="$dir\Flip3D.exe"; $run='HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$lnk="$env:APPDATA\Microsoft\Internet Explorer\Quick Launch\Window Switcher.lnk"
Get-Process Flip3D -EA SilentlyContinue | Where-Object Path -eq $exe | Stop-Process -Force; Start-Sleep -m 500
if($Uninstall){ Remove-ItemProperty $run Flip3D -EA SilentlyContinue; Remove-Item $dir -Recurse -Force -EA SilentlyContinue; 'removed'; return }
$clang="$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe"; New-Item -ItemType Directory -Force $dir | Out-Null
$inc="$env:TEMP\flip3d-build"; New-Item -ItemType Directory -Force $inc | Out-Null
$t=[IO.File]::ReadAllText((Resolve-Path $Source)) -replace "`r",''
function Edit-Source($from,$to,$end){ $a=$script:t.IndexOf($from); if($a -lt 0){ throw "not found in the source: $from" }; $b=$a+$from.Length
  if($end){ $b=$script:t.IndexOf($end,$a); if($b -lt 0){ throw "not found: $end" } }; $script:t=$script:t.Remove($a,$b-$a).Insert($a,$to) }
# The original holds back every press of the Windows key. Here the key passes at once and only Tab is taken, so other shortcuts are untouched.
$hook=$t.IndexOf('LRESULT CALLBACK LowLevelKeyboardProc'); $head=$t.Substring(0,$hook); $t=$t.Substring($hook)
Edit-Source '        if (down)' @'
        if (down) { g_windowsKeyMask |= bit; break; }
        g_windowsKeyMask &= ~bit;
        if (!g_windowsKeyMask && engaged) PostMessageW(g_hostWindow, kHostCommitMessage, 0, 0);
        break;
    }

'@ '    case VK_LCONTROL:'
# An unused key in between keeps the Start menu from opening when the Windows key is released.
Edit-Source '            g_suppressTabUntilUp = true;' "            g_suppressTabUntilUp = true;`n            if (!engaged) { keybd_event(0xE8, 0, 0, kReplayedWindowsKeyTag); keybd_event(0xE8, 0, KEYEVENTF_KEYUP, kReplayedWindowsKeyTag); }"
# Keyboard hooks don't see keys typed into administrator windows; a registered hotkey does.
Edit-Source '    SetEvent(g_keyboardReadyEvent);' "    RegisterHotKey(nullptr, 0x3D3D, MOD_WIN | MOD_NOREPEAT, VK_TAB);`n    SetEvent(g_keyboardReadyEvent);"
Edit-Source '            if (msg.message == WM_HOTKEY && msg.wParam == kHotkeyIdCtrlWinTab)' "            if (msg.message == WM_HOTKEY && msg.wParam == 0x3D3D) QueueNativeActivation(false, true);`n            else if (msg.message == WM_HOTKEY && msg.wParam == kHotkeyIdCtrlWinTab)"
[IO.File]::WriteAllText("$inc\flip3dcomp.wh.cpp",$head+$t)
& $clang --target=x86_64-w64-mingw32 -O2 -std=c++23 -municode -mwindows -static -DUNICODE -D_UNICODE "-I$PSScriptRoot\shim" "-I$inc" -o $exe "$PSScriptRoot\main.cpp" -lcomdlg32 -lwindowscodecs -lole32 -loleaut32 -loleacc -luuid -ladvapi32 -ldxgi -ld3d11 -ldcomp -ldwmapi -lgdi32 -luser32 -lshell32
if($LASTEXITCODE){ throw 'build failed' }
Set-ItemProperty $run Flip3D "`"$exe`""; if(Test-Path $lnk){ "shortcut: $((New-Object -ComObject WScript.Shell).CreateShortcut($lnk).TargetPath)" }
$hwnd=0; (New-Object -ComObject Shell.Application).Windows().FindWindowSW(0,0,8,[ref]$hwnd,1).Document.Application.ShellExecute($exe); 'installed'   # by the desktop, so without administrator rights
