# Replaces the Microsoft Store build of Claude (cannot update on LTSC, no Store) with the
# direct build from claude.ai/download, which updates itself. Settings, sign-in and sessions are
# moved over. Run it from a normal PowerShell window (or a scheduled task), not from inside Claude:
# Claude is closed while it runs. Work folder, backup and log: %LOCALAPPDATA%\Win7ify\claude-reinstall.
$ErrorActionPreference = 'Stop'
$here     = Join-Path $env:LOCALAPPDATA 'Win7ify\claude-reinstall'
$setup    = Join-Path $here 'ClaudeSetup.exe'
New-Item -ItemType Directory -Force $here | Out-Null
$oldFam   = 'AnthropicPBC.Claude_fnn82j28hfe8t'
$dataRoot = "$env:LOCALAPPDATA\Claude-Data"            # Claude keeps settings/sign-in/sessions here, per package family
$oldData  = Join-Path $dataRoot $oldFam.ToLower()
$stamp    = Get-Date -Format 'yyyyMMdd-HHmmss'
$backup   = Join-Path $here "backup-$stamp"
Start-Transcript -Path (Join-Path $here 'reinstall.log') -Append | Out-Null
trap { Write-Host "FAILED: $_" -ForegroundColor Red; Stop-Transcript | Out-Null; Read-Host 'Press Enter to close'; exit 1 }
Start-Sleep -Seconds 30          # time to finish what is open in Claude

function Stop-Claude {
    # Kill every Claude process tree; some children (the Claude Code CLI) refuse a direct kill but die with the tree.
    $ErrorActionPreference = 'Continue'   # some children (this session's shells) refuse to die; that is fine
    foreach ($p in Get-CimInstance Win32_Process -Filter "Name='Claude.exe' OR Name='claude.exe'") {
        cmd.exe /c "taskkill /F /T /PID $($p.ProcessId) >nul 2>nul"
        Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Seconds 4
    $left = Get-Process claude -ErrorAction SilentlyContinue
    if ($left) { Write-Host "   still running: $($left.Id -join ', ') (continuing)" }
}

function Copy-Data($from, $to, [switch]$Soft) {
    $skip = 'Cache','Code Cache','GPUCache','GPUPersistentCache','GrShaderCache','ShaderCache','DawnGraphiteCache','DawnWebGPUCache','Crashpad','logs','claude-code','claude-code-spare'
    robocopy $from $to /E /R:1 /W:1 /NFL /NDL /NP /XD @skip /XF lockfile | Out-Null
    if ($LASTEXITCODE -ge 8) { if ($Soft) { Write-Host "   some files skipped (robocopy $LASTEXITCODE), original stays in Claude-Data" -ForegroundColor Yellow } else { throw "copy $from -> $to failed (robocopy $LASTEXITCODE)" } }
}

if (-not (Test-Path $setup)) {
    Write-Host 'Downloading the Claude installer...' -ForegroundColor Cyan
    # The download page's Windows link; it redirects to the current ClaudeSetup-*.exe
    $ua = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0 Safari/537.36'
    curl.exe -fsSL -A $ua -o $setup 'https://claude.ai/api/desktop/win32/x64/setup/latest/redirect'
    if ($LASTEXITCODE -ne 0) { throw "Download failed (curl $LASTEXITCODE). Get it from https://claude.ai/download and save it as $setup" }
}
$sig = Get-AuthenticodeSignature $setup
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'O="?Anthropic, PBC') { throw 'Installer is not validly signed by Anthropic, stopping.' }
if (-not (Test-Path $oldData)) { throw "Data folder not found: $oldData" }

Write-Host '1/6 Closing Claude...' -ForegroundColor Cyan
Stop-Claude

Write-Host "2/6 Backing up data -> $backup" -ForegroundColor Cyan
New-Item -ItemType Directory -Force $backup | Out-Null
Copy-Data $oldData (Join-Path $backup 'Claude-Data-store') -Soft
$pkgCache = "$env:LOCALAPPDATA\Packages\$oldFam\LocalCache"
if (Test-Path $pkgCache) { robocopy $pkgCache (Join-Path $backup 'Store-LocalCache') /E /R:1 /W:1 /NFL /NDL /NP | Out-Null }

Write-Host '3/6 Installing the direct build (accept anything the installer asks)...' -ForegroundColor Cyan
Start-Process $setup -Wait
$new = $null
for ($i = 0; $i -lt 60; $i++) {
    $new = Get-AppxPackage -Name '*Claude*' | Where-Object PackageFamilyName -ne $oldFam | Select-Object -First 1
    if ($new) { break }
    Start-Sleep 5
}
if (-not $new) { throw 'Direct build did not install (no new Claude package after 5 min). Nothing was removed.' }
Write-Host "   installed $($new.PackageFamilyName) $($new.Version) at $($new.InstallLocation)"
Get-ChildItem $new.InstallLocation -Recurse -Filter *.exe -Depth 2 -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "   exe: $($_.Name)  (Windhawk frame mod matches Claude.exe)" }
Start-Sleep -Seconds 10
Stop-Claude

Write-Host '4/6 Removing the Microsoft Store build...' -ForegroundColor Cyan
$pkg = Get-AppxPackage -Name AnthropicPBC.Claude | Where-Object PackageFamilyName -eq $oldFam
if ($pkg) {
    try { $pkg | Remove-AppxPackage }
    catch {
        Write-Host "   needs admin rights ($($_.Exception.Message.Split([char]10)[0])) - confirm the UAC prompt" -ForegroundColor Yellow
        Start-Process powershell.exe -Verb RunAs -Wait -ArgumentList "-NoProfile -Command Get-AppxPackage -Name AnthropicPBC.Claude | Where-Object PackageFamilyName -eq '$oldFam' | Remove-AppxPackage"
    }
}
if (Get-AppxPackage -Name AnthropicPBC.Claude | Where-Object PackageFamilyName -eq $oldFam) { throw 'Store build is still installed.' }

Write-Host '5/6 Moving settings, sign-in and sessions into the new build...' -ForegroundColor Cyan
$newData = Join-Path $dataRoot $new.PackageFamilyName.ToLower()
if (Test-Path $newData) {
    Rename-Item $newData "$($new.PackageFamilyName.ToLower()).before-$stamp"
    Write-Host "   old data of the direct build kept as $newData.before-$stamp"
}
Copy-Data $oldData $newData

Write-Host '6/6 Starting Claude...' -ForegroundColor Cyan
$appId = ((Get-AppxPackageManifest $new).Package.Applications.Application | Select-Object -First 1).Id
Start-Process explorer.exe "shell:AppsFolder\$($new.PackageFamilyName)!$appId"
Write-Host "Done. Backup: $backup" -ForegroundColor Green
Stop-Transcript | Out-Null
Unregister-ScheduledTask -TaskName 'ClaudeReinstall' -Confirm:$false -ErrorAction SilentlyContinue
Start-Sleep -Seconds 5



