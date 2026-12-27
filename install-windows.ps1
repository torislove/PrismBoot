# Per-user Windows installer for PrismBoot Companion (no admin required).
# Adds PrismBoot status helper + offline simulator + Desktop & Start Menu shortcuts.
# Never modifies BCD, EFI boot order, or Windows Update settings.
$ErrorActionPreference = 'Stop'

$Src = Split-Path -Parent $MyInvocation.MyCommand.Path
$InstallDir = Join-Path $env:LOCALAPPDATA 'PrismBoot'
New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null

foreach ($file in @('PrismBoot-Status.cmd', 'index.html', 'SIMPLE_GUIDE.md', 'README.md', 'LICENSE', 'LICENSE-MIT', 'DISCLAIMER.md')) {
    $path = Join-Path $Src $file
    if (Test-Path $path) {
        Copy-Item -Force -LiteralPath $path -Destination (Join-Path $InstallDir $file)
    }
}
$assets = Join-Path $Src 'assets'
if (Test-Path $assets) {
    Copy-Item -Force -Recurse -LiteralPath $assets -Destination (Join-Path $InstallDir 'assets')
}

$Wsh = New-Object -ComObject WScript.Shell
$Desktop = [Environment]::GetFolderPath('Desktop')
$StartMenu = Join-Path ([Environment]::GetFolderPath('StartMenu')) 'Programs'

foreach ($target in @($Desktop, $StartMenu)) {
    if (Test-Path $target) {
        $lnk = $Wsh.CreateShortcut((Join-Path $target 'PrismBoot.lnk'))
        $lnk.TargetPath = Join-Path $InstallDir 'PrismBoot-Status.cmd'
        $lnk.WorkingDirectory = $InstallDir
        $lnk.Description = 'PrismBoot Windows Dual-Boot Companion (read-only status & settings)'
        $lnk.Save()
    }
}

Write-Host "PrismBoot Windows Companion installed to $InstallDir"
Write-Host "Launch 'PrismBoot' from your Desktop or Start Menu. No boot settings were changed."
