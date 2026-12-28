# GRUB with a Windows 7 skin

GRUB 2.12 that looks like the text menu "Windows Boot Manager" of Windows 7. It has its own line in the BIOS boot menu and three choices:

- **Windows 7**: the check screen and the animation of `win7-boot`, then Windows by its own boot entry;
- **Windows 10 (usual start)**: the usual Windows Boot Manager;
- **BIOS Setup**.

The first choice starts by itself after 10 seconds.

Like any boot loader, GRUB hands over to Windows and cannot draw after that. The maker's logo before GRUB is shown by the firmware.

## Installing

Secure Boot must be off. Take `grub-2.12-for-windows.zip` from <https://ftp.gnu.org/gnu/grub/> and unpack it. Build and install `win7-boot` first.

```powershell
.\Make-Skin.ps1                                   # draws theme\ for a 2880x1800 screen; uses the screen font of win7-boot
.\Install-Win7Grub.ps1 -Grub <unpacked folder>    # -Remove takes it away
```
