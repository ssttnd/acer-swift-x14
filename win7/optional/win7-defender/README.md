# Windows Defender in the Windows 7 style

A replacement window for the antivirus that is built into Windows 10. It looks like the Windows 7 program
and talks to the current service, which the original Windows 7 window cannot do.

- Pages: Home, Scan (quick, full, custom), History, Tools, Options, SpyNet, Quarantined items, Allowed items.
- Pictures come from the Windows 7 `MsMpRes.dll`; larger ones are taken from `%ProgramData%\Windhawk\hidpi-art\MsMpRes.dll`.
- Options, SpyNet, Quarantined items and Allowed items need administrator rights. The window restarts with them
  and keeps its place, its size and the Back/Forward history.

`Install-WindowsDefender.ps1` builds the program and puts it in `C:\Program Files\Defender-7\MSASCui.exe`,
the file that the Control Panel item already starts. The original is kept beside it as `MSASCui.win7.exe`.
`-Uninstall` puts it back. The protected registry keys of the antivirus are not touched.
