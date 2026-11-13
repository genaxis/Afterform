# Backup copy of the whole project folder (the one that holds this Utilities folder). Daily work goes through Perforce; this script only refreshes the copies
# on disk E (and on GitHub once it is connected). You do not need to know Git to use it.
# Usage: powershell -ExecutionPolicy Bypass -File Utilities\SaveProject.ps1 "What changed"

param(
    # Short description of what changed; shown in the history.
    [string]$Message = "Snapshot"
)

$ErrorActionPreference = "Stop"

# The project folder: the parent of the folder this script lies in.
$Root = Split-Path -Parent $PSScriptRoot

# Git that comes with Visual Studio; a normal Git from PATH is used when one is installed.
$Git = "D:\Programs\Visual_Studio_2022\Files\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe"
if (Get-Command git -ErrorAction SilentlyContinue) { $Git = "git" }

# Part of the project folder belongs to the account of an older Windows install, so Git asks to confirm it trusts this folder.
# The confirmation is valid only while this script runs, and only for these two paths.
$env:GIT_CONFIG_COUNT = "2"
$env:GIT_CONFIG_KEY_0 = "safe.directory"
$env:GIT_CONFIG_VALUE_0 = ($Root -replace '\\', '/')
$env:GIT_CONFIG_KEY_1 = "safe.directory"
$env:GIT_CONFIG_VALUE_1 = "E:/GamedevBackups/Gamedev.git"

# GitHub opens only through the VPN here: use the proxy Windows is set to, for this run only.
$Internet = Get-ItemProperty "HKCU:\Software\Microsoft\Windows\CurrentVersion\Internet Settings"
if ($Internet.ProxyEnable -eq 1 -and $Internet.ProxyServer) {
    $env:HTTPS_PROXY = "http://" + $Internet.ProxyServer
    $env:HTTP_PROXY = $env:HTTPS_PROXY
}

Set-Location $Root

& $Git add -A
if ($LASTEXITCODE -ne 0) { throw "Git could not add the files." }

# Commit only when something changed.
& $Git diff --cached --quiet
if ($LASTEXITCODE -ne 0) {
    & $Git commit -m $Message
    if ($LASTEXITCODE -ne 0) { throw "Git could not make the snapshot." }
} else {
    Write-Output "No changes since the last snapshot."
}

# Send the snapshot to every copy: the E drive, and GitHub once it is connected.
foreach ($Remote in (& $Git remote)) {
    & $Git push $Remote main
    if ($LASTEXITCODE -ne 0) { throw "Could not send the snapshot to $Remote. For GitHub, check that the VPN is on." }
}
Write-Output "Saved."
