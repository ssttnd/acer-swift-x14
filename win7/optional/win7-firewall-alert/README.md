# Firewall alert

The "Windows Security Alert" window comes from Classic 7's `FirewallControlPanel.dll` (6.1.7779). If the administrator prompt after
"Allow access" is refused or closed, the library uses an object it never got and the window crashes. `patch.pl` adds the missing check:

    perl patch.pl FirewallControlPanel.dll FirewallControlPanel-fixed.dll

Then replace the file in `C:\Windows\System32` (keep the original) and update it in Win7Restore.
