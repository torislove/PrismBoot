@echo off
setlocal
title PrismBoot - Windows Companion (by Kadiyala Manoj - scraper.co.in)
set "PRISM_DIR=%LOCALAPPDATA%\PrismBoot"
set "PRISM_LOG=%PRISM_DIR%\launch.log"
set "APP_LOCAL=%~dp0PrismBoot-App.ps1"
set "APP_INST=%PRISM_DIR%\PrismBoot-App.ps1"

if /I not "%~1"=="-cli" (
  if exist "%APP_LOCAL%" (
    if not exist "%PRISM_DIR%" mkdir "%PRISM_DIR%" >nul 2>&1
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%APP_LOCAL%" 2>>"%PRISM_LOG%"
    if errorlevel 1 (
      echo.
      echo PrismBoot GUI could not start. Error log saved to: %PRISM_LOG%
      type "%PRISM_LOG%" 2>nul
      pause
    )
    exit /b 0
  )
  if exist "%APP_INST%" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%APP_INST%" 2>>"%PRISM_LOG%"
    if errorlevel 1 (
      echo.
      echo PrismBoot GUI could not start. Error log saved to: %PRISM_LOG%
      type "%PRISM_LOG%" 2>nul
      pause
    )
    exit /b 0
  )

  cls
  echo =================================================================
  echo   PrismBoot Windows App is not installed on this PC yet!
  echo   Made with love in India  ^|  Kadiyala Manoj  ^|  scraper.co.in
  echo =================================================================
  echo.
  echo   Installing gives you:
  echo     - 1-click switch back to Linux (Ubuntu, Fedora, Arch...)
  echo     - Resume safe links and notes from Linux (PrismCapsule)
  echo     - Fix UTC clock drift (stops random app/Antigravity sign-outs!)
  echo     - Live GitHub updates with SHA-256 checksum verification
  echo.
  choice /c YNG /n /m "  [Y] Download & Install from GitHub  [G] Open GitHub Page  [N] Skip: "
  if errorlevel 3 goto :cli_home
  if errorlevel 2 (
    start "" "https://github.com/torislove/PrismBoot/releases/latest"
    exit /b 0
  )
  echo.
  echo   Downloading verified PrismBoot installer from GitHub...
  powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "irm https://raw.githubusercontent.com/torislove/PrismBoot/main/install-windows.ps1 | iex"
  if errorlevel 1 (
    echo.
    echo   Could not complete automatic install. Opening GitHub releases page...
    start "" "https://github.com/torislove/PrismBoot/releases/latest"
    pause
  )
  exit /b 0
)

:cli_home
cls
echo    PRISMBOOT  /  Kadiyala Manoj (scraper.co.in)  /  MIT OR Apache-2.0
echo.
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $report=@('PrismBoot - Windows status', (Get-Date).ToString('s')); try { $info=New-Object -ComObject Microsoft.Update.SystemInfo; if ($info.RebootRequired) { $report+='Windows Update requests a restart. Select Windows if the boot menu appears.' } else { $report+='Windows Update reports no restart requirement.' } } catch { $report+='Windows Update status unavailable.' }; try { if (Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Component Based Servicing\RebootPending') { $report+='Component Servicing (CBS) pending reboot detected.' } } catch {}; try { $report+='Time zone: '+(Get-TimeZone).Id; $rtc=(Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\TimeZoneInformation' -Name RealTimeIsUniversal -ErrorAction SilentlyContinue).RealTimeIsUniversal; $rtcText=$(if($rtc -eq 1){'Enabled (recommended)'}else{'Not set (may drift +5h30m with Linux and sign apps out!)'}); $report+='Hardware clock UTC (RealTimeIsUniversal): '+$rtcText; $report+='Time service: '+(Get-Service W32Time).Status; $report+='Bluetooth service: '+(Get-Service bthserv).Status } catch { $report+='Device status incomplete.' }; try { $fs=(Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Power' -Name HiberbootEnabled -ErrorAction SilentlyContinue).HiberbootEnabled; if($fs -eq 1){ $report+='Fast Startup: Enabled (shared NTFS volumes may stay locked in Linux)' } else { $report+='Fast Startup: Disabled' } } catch {}; try { $parts=@(Get-Partition | Where-Object { $_.GptType -match '0fc63daf-8483-4772-8e79-3d69d8477de4|4f68bce3-e8cd-4db1-96e7-fbcaf984b709' }); $report+='Linux-type partitions found: '+$parts.Count } catch { $report+='Partition scan unavailable.' }; try { $lines=& (Join-Path $env:SystemRoot 'System32/bcdedit.exe') /enum firmware 2>$null; if ($LASTEXITCODE -ne 0) {throw 'Access denied'}; $found=@($lines | Select-String -Pattern '\\EFI\\(ubuntu|debian|fedora|opensuse|arch|linux|manjaro|pop_os|nixos|linuxmint|rocky|almalinux|gentoo|kali|elementary)\\' | ForEach-Object { $_.Matches[0].Groups[1].Value } | Sort-Object -Unique); if ($found.Count) { $report+='Linux firmware entries: '+($found -join ', ') } else { $report+='No recognized Linux firmware paths.' } } catch { $report+='For firmware details right-click PrismBoot-Status.cmd and choose Run as administrator.' }; $report+='No automatic boot changes made.'; $report | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $env:LOCALAPPDATA 'PrismBoot-status.txt'); $report"
echo.
echo   [1] Windows Update    [2] Date and time    [3] Bluetooth    [4] Wi-Fi
echo   [G] Download / Update PrismBoot App from GitHub    [R] Refresh    [Q] Exit
choice /c 1234GRQ /n /m "Choose an option: "
if errorlevel 7 exit /b
if errorlevel 6 goto cli_home
if errorlevel 5 (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "irm https://raw.githubusercontent.com/torislove/PrismBoot/main/install-windows.ps1 | iex"
  pause
  goto cli_home
)
if errorlevel 4 (start "" ms-settings:network-wifi) else if errorlevel 3 (start "" ms-settings:bluetooth) else if errorlevel 2 (start "" ms-settings:dateandtime) else (start "" ms-settings:windowsupdate)
pause
goto cli_home
