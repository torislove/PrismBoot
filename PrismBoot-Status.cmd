@echo off
setlocal
title PrismBoot - Windows Companion
if exist "%~dp0PrismBoot-App.ps1" (
  if not "%~1"=="-cli" (
    start "" powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0PrismBoot-App.ps1"
    exit /b 0
  )
)
:home
cls
echo    PRISMBOOT     /     Open-Source Multi-Boot Companion (Apache-2.0)
echo.
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $report=@('PrismBoot - Windows status', (Get-Date).ToString('s')); try { $info=New-Object -ComObject Microsoft.Update.SystemInfo; if ($info.RebootRequired) { $report+='Windows Update requests a restart. Select Windows if the boot menu appears.' } else { $report+='Windows Update reports no restart requirement. Other installers may still need a restart.' } } catch { $report+='Windows Update status unavailable.' }; try { if (Test-Path 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Component Based Servicing\RebootPending') { $report+='Component Servicing (CBS) pending reboot detected.' } } catch {}; try { $report+='Time zone: '+(Get-TimeZone).Id; $rtc=(Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\TimeZoneInformation' -Name RealTimeIsUniversal -ErrorAction SilentlyContinue).RealTimeIsUniversal; $rtcText=$(if($rtc -eq 1){'Enabled (recommended)'}else{'Not set (may drift with Linux)'}); $report+='Hardware clock UTC (RealTimeIsUniversal): '+$rtcText; $report+='Time service: '+(Get-Service W32Time).Status; $report+='Bluetooth service: '+(Get-Service bthserv).Status } catch { $report+='Device status incomplete.' }; try { $fs=(Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Power' -Name HiberbootEnabled -ErrorAction SilentlyContinue).HiberbootEnabled; if($fs -eq 1){ $report+='Fast Startup: Enabled (shared NTFS volumes may stay locked in Linux)' } else { $report+='Fast Startup: Disabled' } } catch {}; try { $parts=@(Get-Partition | Where-Object { $_.GptType -match '0fc63daf-8483-4772-8e79-3d69d8477de4|4f68bce3-e8cd-4db1-96e7-fbcaf984b709' }); $report+='Linux-type partitions found: '+$parts.Count } catch { $report+='Partition scan unavailable.' }; try { $lines=& (Join-Path $env:SystemRoot 'System32/bcdedit.exe') /enum firmware 2>$null; if ($LASTEXITCODE -ne 0) {throw 'Access denied'}; $found=@($lines | Select-String -Pattern '\\EFI\\(ubuntu|debian|fedora|opensuse|arch|linux|manjaro|pop_os|nixos|linuxmint|rocky|almalinux|gentoo|kali|elementary)\\' | ForEach-Object { $_.Matches[0].Groups[1].Value } | Sort-Object -Unique); if ($found.Count) { $report+='Linux firmware entries: '+($found -join ', ') } else { $report+='No recognized Linux firmware paths.' } } catch { $report+='For firmware details right-click PrismBoot-Status.cmd and choose Run as administrator.' }; $report+='BitLocker reminder: keep your recovery key offline before changing firmware boot order.'; $report+='No automatic boot changes made.'; $report | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $env:LOCALAPPDATA 'PrismBoot-status.txt'); $report"
echo.
echo   [1] Windows Update    [2] Date and time    [3] Bluetooth
echo   [4] Wi-Fi             [5] Boot help        [R] Refresh   [Q] Exit
choice /c 12345RQ /n /m "Choose an option: "
if errorlevel 7 exit /b
if errorlevel 6 goto home
if errorlevel 5 goto help
if errorlevel 4 (start "" ms-settings:network-wifi) else if errorlevel 3 (start "" ms-settings:bluetooth) else if errorlevel 2 (start "" ms-settings:dateandtime) else (start "" ms-settings:windowsupdate)
pause
goto home
:help
echo Select Windows on each restart until Windows Update finishes.
echo Select your Linux distribution to return to Linux.
echo Advanced options offers older kernels and recovery mode.
echo In PrismBoot UEFI press H for help, C for high contrast, T for text, G to retry graphics.
echo To restore standard GRUB, start Linux and run uninstall or Restore Standard GRUB.
echo This helper reports status and opens settings. It does not modify boot files.
pause
goto home
