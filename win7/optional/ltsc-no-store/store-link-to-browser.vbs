' Handler for ms-windows-store: links on Windows LTSC (no Microsoft Store).
' Opens the matching apps.microsoft.com page in the default browser instead of crashing OpenWith.exe.
Dim url, target, re, m
If WScript.Arguments.Count > 0 Then url = WScript.Arguments(0) Else url = ""
target = "https://apps.microsoft.com/"
Set re = New RegExp
re.IgnoreCase = True
re.Pattern = "(?:productid|pfn)=([A-Za-z0-9._-]+)"
Set m = re.Execute(url)
If m.Count > 0 Then
  target = "https://apps.microsoft.com/detail/" & m(0).SubMatches(0)
ElseIf InStr(1, url, "downloadsandupdates", 1) > 0 Or InStr(1, url, "updates", 1) > 0 Then
  ' Store "check for updates" page has no web equivalent; Claude's own page is the useful one here
  target = "https://claude.ai/download"
End If
CreateObject("WScript.Shell").Run """" & target & """", 1, False
