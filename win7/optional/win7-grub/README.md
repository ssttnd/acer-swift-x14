# GRUB with a Windows 7 skin

GRUB 2.12 that looks like the text menu "Windows Boot Manager" of Windows 7. `Win7Boot.efi` ("Windows 7 Boot (test)" in the BIOS boot menu) starts it right after the AMIBIOS check screen, but only when it finds a Linux on the EFI partition. The menu then waits 10 seconds: Windows 7, Windows 10 (usual start), the systems found, BIOS Setup. With Windows alone GRUB does not run at all.

The menu has not been tried on a real start yet.

Like any boot loader, GRUB hands over to Windows and cannot draw after that. The maker's logo before GRUB is shown by the firmware.

## Installing

Secure Boot must be off. Take `grub-2.12-for-windows.zip` from <https://ftp.gnu.org/gnu/grub/> and unpack it. Build and install `win7-boot` first.

```powershell
.\Make-Skin.ps1                                   # draws theme\ for a 2880x1800 screen; uses the screen font of win7-boot
.\Install-Win7Grub.ps1 -Grub <unpacked folder>    # -Remove takes it away
```
