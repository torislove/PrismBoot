# PrismBoot Windows Companion — One-Click Installer (Local or Direct from GitHub!)
# Run directly in PowerShell (no admin required):
#   irm https://raw.githubusercontent.com/torislove/PrismBoot/main/install-windows.ps1 | iex
#
# Never bypasses UAC/SmartScreen or modifies BCD/EFI boot order.
# Dual-licensed MIT OR Apache-2.0 · Experimental AS-IS policy (see DISCLAIMER.md).
$ErrorActionPreference = 'Stop'

$Repo = 'torislove/PrismBoot'
$InstallDir = Join-Path $env:LOCALAPPDATA 'PrismBoot'
$ScriptDir = if ($MyInvocation.MyCommand.Path) { Split-Path -Parent $MyInvocation.MyCommand.Path } else { '' }
$LocalBundle = if ($ScriptDir) { Join-Path $ScriptDir 'PrismBoot-Status.cmd' } else { '' }

Write-Host ""
Write-Host "=========================================" -ForegroundColor Cyan
Write-Host "  PrismBoot Windows Installer" -ForegroundColor White
Write-Host "  Made with love in India · scraper.co.in" -ForegroundColor DarkCyan
Write-Host "=========================================" -ForegroundColor Cyan
Write-Host ""

$SrcDir = $null
$TempDir = $null

try {
    if ($LocalBundle -and (Test-Path -LiteralPath $LocalBundle)) {
        Write-Host "Installing from local PrismBoot folder..." -ForegroundColor Green
        $SrcDir = $ScriptDir
    } else {
        Write-Host "Checking latest PrismBoot release on GitHub ($Repo)..." -ForegroundColor Cyan
        $Headers = @{ 'User-Agent' = 'PrismBoot-Installer' }
        $Release = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers $Headers -ErrorAction Stop
        $ZipAsset = $Release.assets | Where-Object { $_.name -like '*-windows.zip' } | Select-Object -First 1
        $SumAsset = $Release.assets | Where-Object { $_.name -eq 'SHA256SUMS.txt' } | Select-Object -First 1
        if (-not $ZipAsset) { throw "Could not find Windows release zip in $($Release.tag_name)." }

        $TempDir = Join-Path ([IO.Path]::GetTempPath()) ("prismboot-" + [Guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Force -Path $TempDir | Out-Null
        $ZipPath = Join-Path $TempDir $ZipAsset.name

        Write-Host "Downloading $($ZipAsset.name) ($($Release.tag_name))..." -ForegroundColor Cyan
        Invoke-WebRequest -Uri $ZipAsset.browser_download_url -OutFile $ZipPath -Headers $Headers -UseBasicParsing

        if ($SumAsset) {
            $SumPath = Join-Path $TempDir 'SHA256SUMS.txt'
            Invoke-WebRequest -Uri $SumAsset.browser_download_url -OutFile $SumPath -Headers $Headers -UseBasicParsing
            $ExpectedLine = Get-Content -LiteralPath $SumPath | Where-Object { $_ -match [regex]::Escape($ZipAsset.name) } | Select-Object -First 1
            if ($ExpectedLine) {
                $ExpectedHash = ($ExpectedLine -split '\s+')[0].ToLower()
                $ActualHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $ZipPath).Hash.ToLower()
                if ($ActualHash -ne $ExpectedHash) {
                    throw "SHA-256 verification FAILED! Expected $ExpectedHash, got $ActualHash."
                }
                Write-Host "SHA-256 checksum verified OK!" -ForegroundColor Green
            }
        }

        $ExtractDir = Join-Path $TempDir 'extract'
        Expand-Archive -LiteralPath $ZipPath -DestinationPath $ExtractDir -Force
        $Inner = Get-ChildItem -Directory -LiteralPath $ExtractDir | Select-Object -First 1
        $SrcDir = if ($Inner) { $Inner.FullName } else { $ExtractDir }
    }

    New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
    foreach ($file in @('PrismBoot-App.ps1', 'PrismBoot-Status.cmd', 'index.html', 'SIMPLE_GUIDE.md', 'README.md', 'LICENSE', 'LICENSE-MIT', 'DISCLAIMER.md')) {
        $path = Join-Path $SrcDir $file
        if (Test-Path -LiteralPath $path) {
            Copy-Item -Force -LiteralPath $path -Destination (Join-Path $InstallDir $file)
        }
    }
    $assets = Join-Path $SrcDir 'assets'
    if (Test-Path -LiteralPath $assets) {
        Copy-Item -Force -Recurse -LiteralPath $assets -Destination (Join-Path $InstallDir 'assets')
    }

    $Wsh = New-Object -ComObject WScript.Shell
    foreach ($target in @([Environment]::GetFolderPath('Desktop'), (Join-Path ([Environment]::GetFolderPath('StartMenu')) 'Programs'))) {
        if (Test-Path -LiteralPath $target) {
            $lnk = $Wsh.CreateShortcut((Join-Path $target 'PrismBoot.lnk'))
            $lnk.TargetPath = 'powershell.exe'
            $lnk.Arguments = "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$(Join-Path $InstallDir 'PrismBoot-App.ps1')`""
            $lnk.WorkingDirectory = $InstallDir
            $lnk.Description = 'PrismBoot Windows Dual-Boot Companion (https://github.com/torislove/PrismBoot)'
            $lnk.Save()
        }
    }

    Set-Content -LiteralPath (Join-Path $InstallDir '.installed') -Value '1.0.0' -Encoding UTF8
    Write-Host ""
    Write-Host "PrismBoot Windows Companion installed to: $InstallDir" -ForegroundColor Green
    Write-Host "Launching PrismBoot Windows GUI..." -ForegroundColor Cyan
    Start-Process -FilePath 'powershell.exe' -ArgumentList "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$(Join-Path $InstallDir 'PrismBoot-App.ps1')`""
    Write-Host "Desktop & Start Menu shortcuts created. No boot settings were changed." -ForegroundColor Gray
    Write-Host "Source & support: https://github.com/torislove/PrismBoot  |  https://scraper.co.in" -ForegroundColor Cyan
} finally {
    if ($TempDir -and (Test-Path -LiteralPath $TempDir)) {
        Remove-Item -Recurse -Force -LiteralPath $TempDir -ErrorAction SilentlyContinue
    }
}
