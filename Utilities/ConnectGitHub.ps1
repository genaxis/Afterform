# Connects a private GitHub repository as the off-site copy and sends the whole project there.
# Usage: powershell -ExecutionPolicy Bypass -File Utilities\ConnectGitHub.ps1 "https://github.com/NAME/REPOSITORY.git"
# The first run opens a browser window to sign in to GitHub. After that Utilities\SaveProject.ps1 sends every snapshot to GitHub too.

param(
    # Address of the empty private repository.
    [Parameter(Mandatory = $true)]
    [string]$Url
)

$ErrorActionPreference = "Stop"

# The project folder: the parent of the folder this script lies in.
$Root = Split-Path -Parent $PSScriptRoot

# Git that comes with Visual Studio; a normal Git from PATH is used when one is installed.
$Git = "D:\Programs\Visual_Studio_2022\Files\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe"
if (Get-Command git -ErrorAction SilentlyContinue) { $Git = "git" }

# See SaveProject.ps1: the confirmation is valid only while this script runs.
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

if ((& $Git remote) -contains "github") {
    & $Git remote set-url github $Url
} else {
    & $Git remote add github $Url
}

& $Git push github main
if ($LASTEXITCODE -ne 0) { throw "Could not send the project to GitHub." }
Write-Output "The project is on GitHub."
