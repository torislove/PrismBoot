$ErrorActionPreference='Stop'
$line = Get-Content "$PSScriptRoot/../PrismBoot-Status.cmd" | Where-Object { $_ -like 'powershell.exe *' }
$body = ($line -split '-Command "',2)[1].TrimEnd('"')
$null = [scriptblock]::Create($body)
$pattern = ($body -split "-Pattern '",2)[1].Split("'")[0]
if ('path   \EFI\ubuntu\shimx64.efi' -notmatch $pattern) { throw 'Missing Ubuntu' }
if ('path   \EFI\Microsoft\Boot\bootmgfw.efi' -match $pattern) { throw 'Wrong Windows match' }
'Windows report syntax and firmware path tests passed'
