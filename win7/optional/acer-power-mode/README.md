# AcerPowerMode

Lightweight replacement for the power-mode part of Acer Sense, written for the **Acer Swift X 14 (SFX14-72G)**. Tested on Windows 10 LTSC 2021 with a Windows 7–style shell.

## What it does

- **Fn+F** cycles **Silent → Balanced → Performance**. A small Windows 7–style OSD appears at the top of the screen.
- The mode **does not depend on AC/battery**: you always pick it yourself. When the power source changes, the chosen mode is re-applied.
- Tray icon: left click switches to the next mode, right click opens a menu (modes and Exit).
- Fn+F is swallowed so it no longer reaches Explorer, where it caused repeated desktop refreshes.
- Runs at logon through a scheduled task with highest privileges, so there is no UAC prompt.

## How modes are applied

1. **Acer firmware**: WMI `root\wmi:APGeAction.SetFunction(0x07 | mode << 16)` with modes 2 = Silent, 0 = Balanced, 3 = Performance (layout from [acer-wmi-ext](https://github.com/Lumpiasty/acer-wmi-ext)). On this model the firmware accepts it, but `GetFunction(0x07)` does not report the mode back.
2. **Windows CPU limits**, the same on AC and battery:

| Mode | Turbo Boost | Max CPU | EPP | Power overlay |
|---|---|---|---|---|
| Silent | off | 30% | 100 | Best power efficiency |
| Balanced | on | 100% | 33 | Recommended |
| Performance | on | 100% | 0 | Best performance |

## Optional FanGuard (all modes)

The installer leaves fan control to the firmware by default. To enable experimental FanGuard at logon, add `--fan-guard` to the arguments of the `AcerPowerMode` scheduled task and restart the task. Remove the argument and restart the task to return to firmware control. Fn+F, the tray menu and the power profiles work either way.

The firmware stops the fans by itself when the temperature drops below about 40 °C. The app uses this in every mode: it keeps **35 °C** in the EC temperature registers `0x58` (CPU) and `0x59` (GPU), and the EC spins the fans down smoothly to 0 rpm. There are no start/stop clicks. Once the real temperature reaches the mode's limit, the EC cools with that mode's own curve:

| Mode | Resume override at or below | Release to firmware at or above |
|---|---|---|
| Silent | 62 °C | 70 °C |
| Balanced | 57 °C | 65 °C |
| Performance | 52 °C | 60 °C |

- The EC refreshes the real CPU temperature in `0x58` about every 5 seconds. FanGuard checks both sensors and reapplies the 35 °C override while conditions allow. Between checks it sleeps for 20 ms (previously 2 ms) at normal thread priority, without requesting a 1 ms Windows timer resolution. Actual intervals depend on scheduling and EC response time.
- **Safety:** the app ignores a single out-of-range reading, such as 129 or 198 °C. The EC takes over immediately at the mode's temperature limit, after two consecutive invalid readings from either sensor, or after 20 s without a fresh CPU reading. Faking resumes once valid readings put the temperature at or below the "fans off" value.
- EC access goes through [PawnIO](https://pawnio.eu) (signed open-source driver) with its `LpcACPIEC` module, which only allows ports `0x62` and `0x66`. `install.ps1` downloads both from GitHub and checks their SHA-256 hashes.
- Without PawnIO everything else still works; Silent then only limits the CPU.

### EC timeouts and CPU usage

The 20 ms polling interval alone did not prevent CPU spikes. When the EC missed a reply, the old code checked the output buffer 10,000 times per attempt. A 14-second trace recorded 12 such timeouts, each costing roughly 300 ms of CPU time.

FanGuard now spins briefly for up to 32 unsuccessful checks, then sleeps for 1 ms between checks. Each input or output buffer wait has a 50 ms deadline. Windows scheduling and retries can extend the total transaction time. Reads discard at most 16 stale bytes per attempt, and a mutex timeout stops the operation before any port access.

On one SFX14-72G in Silent, the polling thread used 1.34–2.47% of total CPU during spikes before the fix and 0.027–0.071% in two eight-second samples afterward. The log showed 0 RPM at 62 °C. These short samples measure CPU time. Battery savings have not been established.

To update an existing checkout, run `build.ps1` before `Install.bat` so the installer uses a fresh executable. If you previously enabled FanGuard, check the scheduled task arguments after reinstalling.

### Firmware limitations

Things that did **not** work on this model:
- Acer gaming WMI fan calls (`SetGamingFanBehavior` and `SetGamingFanSpeed`) return status 1.
- Fan curve select `0x54` accepts 0–15, but none of the values is quieter than Silent.
- Forcing the fan level `0x55` to 0 makes the fan click: the EC pulses the motor about once a second, however fast the level is reset.

EC map from the DSDT: EC RAM is memory-mapped at `0xFE800500`. `0x54` is the fan curve (Silent 1, Balanced 0, Performance 2), `0x55` the fan level, `0x58`/`0x59` the CPU/GPU temperature, and `0x5C`–`0x5D` the CPU fan rpm (big-endian). `tools/EcTool.cs` (dump/read/write/scan/hunt) and `tools/amlfields.ps1` (parses EC fields out of a DSDT) are the research tools that found this.

## Fn+F details

On this laptop Fn+F sends `VK_BROWSER_REFRESH` (0xA8) with scan code `E0 67`, in a burst of about 4 presses. It does not raise any WMI event. A low-level keyboard hook on its own thread catches it and debounces it to one press per 350 ms.

## Install

Run `Install.bat`; it asks for admin rights. The script:
1. builds `bin\AcerPowerMode.exe` with the .NET Framework 4 `csc.exe` if it is missing (`build.ps1`),
2. copies it to `C:\Program Files\AcerPowerMode`,
3. runs a self-test (`--test`) that sets each mode, reads it back and dumps the readable Acer WMI values,
4. turns off Intel DPST (screen dimming on battery) through `FeatureTestControl |= 0x10`; this takes effect after a reboot,
5. registers the `AcerPowerMode` logon task and starts it.

State and log: `C:\ProgramData\AcerPowerMode\` (`mode.txt`, `log.txt`).

## Other flags

- `AcerPowerMode.exe --osd <0|2|3>` shows the OSD for that mode (preview only).
- `AcerPowerMode.exe --test <file>` runs the self-test and writes the result to the file (needs admin).

## Uninstall

```powershell
Unregister-ScheduledTask AcerPowerMode -Confirm:$false
Stop-Process -Name AcerPowerMode -Force
Remove-Item 'C:\Program Files\AcerPowerMode','C:\ProgramData\AcerPowerMode' -Recurse -Force
```
