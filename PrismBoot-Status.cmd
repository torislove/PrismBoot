@echo off
setlocal
title PrismBoot - Windows status
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $report=@('PrismBoot - Windows status', (Get-Date).ToString('s')); try { $info=New-Object -ComObject Microsoft.Update.SystemInfo; if ($info.RebootRequired) { $report+='Windows Update requests a restart. Select Windows if GRUB appears.' } else { $report+='Windows Update reports no restart requirement. Other installers may still need a restart.' } } catch { $report+='Windows Update status unavailable.' }; try { $report+='Time zone: '+(Get-TimeZone).Id; $report+='Time service: '+(Get-Service W32Time).Status; $report+='Bluetooth service: '+(Get-Service bthserv).Status } catch { $report+='Device status incomplete.' }; $report+='No automatic boot changes made.'; $report | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $env:LOCALAPPDATA 'PrismBoot-status.txt'); $report"
timeout /t 12 /nobreak >nul
