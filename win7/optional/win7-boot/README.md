# Windows 7 boot screen with an AMIBIOS hardware check

`Win7Boot.efi` starts from its own line in the BIOS boot menu and shows:

1. The check screen of an AMIBIOS 8 board of the Windows 7 time. The font, the emblem and most of the messages come from the BIOS of the ASUS P7P55D (version 2003, 2010). The data is that of this computer.
2. The Windows 7 "Starting Windows" animation.
3. The usual Windows Boot Manager, unchanged.

If `win7-grub` is installed and there is a Linux on the EFI partition, GRUB with its menu runs between 1 and 2; otherwise the program does everything itself. The logs are `boot.log` (check) and `boot2.log` (animation).

Any key skips the screens. What the check really does:

- memory: writes and reads back one place in every 4 KB page of the free memory (not every byte);
- NVMe drives: asks the drive for its S.M.A.R.T. warnings, wear and temperature;
- all drives: reads 32 places over the whole disk; nothing is written to them apart from the log;
- USB: counts the devices the firmware has started.

A problem stops the screen for 15 seconds or until a key is pressed; Windows then starts as usual. The log is `\EFI\Win7Boot\boot.log` on the EFI partition.

"Press any key to skip", "Read test", the figures after "OK" and the bottom line are our own. The animation is the original: 105 frames, 15 a second, 0-59 once, then the flag glows (60-104) one and a half times and the screen goes black. It runs only until the Windows kernel starts; a boot program cannot draw after that. The firmware's own logo comes before any program and stays.

## Building and installing

```powershell
.\Make-Assets.ps1 -Rom P7P55D-ASUS-2003.ROM -Frames <folder with flag0.png ... flag104.png>
.\build.ps1
.\Install-Win7Boot.ps1          # adds the line last, keeps the order of the others; -Remove takes it away
.\Install-Win7Boot.ps1 -Default # the same, and the laptop starts with it by itself
```

The line has its own Windows entry, a copy of the usual one. The maker's logo that Windows Boot Manager would draw after the animation is replaced in memory by a small black square (ACPI table BGRT, the way HackBGRT does it), for this one start only. `bootux disabled` does not hide the logo.

The Acer firmware puts its own boot order back at every shutdown, so a changed order does not last. Its first line, "Windows 7 Animation (test)", pointed to a file that no longer existed; `-Default` puts a copy of the program there and leaves the order alone.

Secure Boot must be off. The boot settings are saved to `Win7Tools\win7-originals\boot` first. `test.c` runs the same code as a Windows program on a pretend firmware and saves pictures.
