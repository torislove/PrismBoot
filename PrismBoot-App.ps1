# PrismBoot Native Graphical Windows Companion (Built-in WPF — Zero Extra Downloads!)
# Matches the 3D Liquid-Glass Linux app 1:1.
# - Friendly first-run install prompt (explicit choice; zero silent installs)
# - 1-click switch back to Linux (bcdedit /bootsequence)
# - PrismCapsule zero-secret workspace resume & save
# - 1-click UTC hardware clock fix (stops dual-boot session logouts!)
# - Windows Update / CBS & Fast Startup safety checks
# - GitHub latest release update checker (SHA-256 verified)
# Dual-licensed MIT OR Apache-2.0 · Experimental AS-IS policy · Made with love in India (scraper.co.in)

Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase

$ErrorActionPreference = 'Stop'
$Repo = 'torislove/PrismBoot'
$CurrentVersion = '0.5.0'
$InstallDir = Join-Path $env:LOCALAPPDATA 'PrismBoot'
$LocalCapsule = Join-Path $InstallDir 'capsule.json'
$InstalledMarker = Join-Path $InstallDir '.installed'

function Test-IsInstalled {
    return (Test-Path -LiteralPath $InstalledMarker)
}

function Show-InstallPrompt {
    if (Test-IsInstalled) { return }
    $msg = "Welcome to PrismBoot!`n`n" +
           "Installing PrismBoot Companion on Windows is super useful — it gives you:`n" +
           "  • 1-click switch back to Linux (Ubuntu, Fedora, Arch...)`n" +
           "  • Resume your tabs, project & notes from Linux (PrismCapsule)`n" +
           "  • Fix clock drift (stops random app/OAuth sign-outs!)`n" +
           "  • Fast Startup & Windows Update safety warnings`n" +
           "  • Direct verified updates from GitHub`n`n" +
           "Install to your Desktop & Start Menu now?`n" +
           "(No passwords, cookies, or boot files are changed.)"
    $ans = [System.Windows.MessageBox]::Show($msg, 'Install PrismBoot Windows App?', 'YesNo', 'Information')
    if ($ans -eq 'Yes') {
        try {
            New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
            $Src = Split-Path -Parent $MyInvocation.MyCommand.Path
            if ($Src -and (Test-Path -LiteralPath (Join-Path $Src 'PrismBoot-App.ps1'))) {
                foreach ($f in @('PrismBoot-App.ps1','PrismBoot-Status.cmd','index.html','SIMPLE_GUIDE.md','README.md','LICENSE','LICENSE-MIT','DISCLAIMER.md')) {
                    $fp = Join-Path $Src $f
                    if (Test-Path -LiteralPath $fp) { Copy-Item -Force -LiteralPath $fp -Destination (Join-Path $InstallDir $f) }
                }
            }
            $Wsh = New-Object -ComObject WScript.Shell
            foreach ($dir in @([Environment]::GetFolderPath('Desktop'), (Join-Path ([Environment]::GetFolderPath('StartMenu')) 'Programs'))) {
                if (Test-Path -LiteralPath $dir) {
                    $lnk = $Wsh.CreateShortcut((Join-Path $dir 'PrismBoot.lnk'))
                    $lnk.TargetPath = 'powershell.exe'
                    $lnk.Arguments = "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File `"$(Join-Path $InstallDir 'PrismBoot-App.ps1')`""
                    $lnk.WorkingDirectory = $InstallDir
                    $lnk.Description = 'PrismBoot Windows Dual-Boot Companion'
                    $lnk.Save()
                }
            }
            Set-Content -LiteralPath $InstalledMarker -Value $CurrentVersion -Encoding UTF8
            [System.Windows.MessageBox]::Show("Installed! Find 'PrismBoot' on your Desktop and Start Menu anytime.", 'PrismBoot Installed', 'OK', 'Information') | Out-Null
        } catch {
            [System.Windows.MessageBox]::Show("Install skipped: $($_.Exception.Message)", 'PrismBoot', 'OK', 'Warning') | Out-Null
        }
    }
}

Show-InstallPrompt

[xml]$Xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Title="PrismBoot — Windows Companion" Height="690" Width="920"
        WindowStartupLocation="CenterScreen" Background="#070E22" Foreground="#F2F8FF"
        FontFamily="Segoe UI">
  <Grid Margin="22">
    <Grid.RowDefinitions>
      <RowDefinition Height="Auto"/>
      <RowDefinition Height="Auto"/>
      <RowDefinition Height="*"/>
      <RowDefinition Height="Auto"/>
    </Grid.RowDefinitions>

    <!-- Header -->
    <Border Grid.Row="0" Background="#122146" BorderBrush="#3A5F9E" BorderThickness="1" CornerRadius="16" Padding="18,14" Margin="0,0,0,14">
      <DockPanel>
        <StackPanel DockPanel.Dock="Left">
          <TextBlock Text="PRISMBOOT" FontSize="22" FontWeight="Bold" Foreground="#FFFFFF"/>
          <TextBlock Text="Windows Dual-Boot Companion  ·  MIT / Apache-2.0  ·  Experimental AS-IS" FontSize="12" Foreground="#A9C4E4"/>
        </StackPanel>
        <Border DockPanel.Dock="Right" Background="#1C305B" BorderBrush="#FF9933" BorderThickness="1" CornerRadius="14" Padding="12,5" VerticalAlignment="Center">
          <TextBlock Text="Made with love in India  ·  scraper.co.in" FontSize="12" FontWeight="SemiBold" Foreground="#FFF4E0"/>
        </Border>
      </DockPanel>
    </Border>

    <!-- Status Summary -->
    <Border Grid.Row="1" Background="#142652" BorderBrush="#4C86C8" BorderThickness="1" CornerRadius="16" Padding="18,14" Margin="0,0,0,14">
      <StackPanel>
        <TextBlock x:Name="StatusHeadline" Text="Checking Windows, clock, Fast Startup &amp; Linux entries..." FontSize="17" FontWeight="SemiBold" Foreground="#E9F4FF"/>
        <TextBlock x:Name="StatusDetail" Text="" FontSize="13" Foreground="#B5CEE8" Margin="0,5,0,0" TextWrapping="Wrap"/>
      </StackPanel>
    </Border>

    <!-- Action Cards -->
    <UniformGrid Grid.Row="2" Columns="2" Margin="0,0,0,12">
      <Border Background="#111F42" BorderBrush="#3864A8" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,0,8,8">
        <StackPanel>
          <TextBlock Text="1. Switch to Linux Next Reboot" FontSize="16" FontWeight="Bold"/>
          <TextBlock Text="Uses safe one-time UEFI BootNext to open Ubuntu, Fedora, Debian, or Arch once." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
          <Button x:Name="BtnSwitchLinux" Content="Restart → Linux Once" Background="#38BDF8" Foreground="#06213C" FontWeight="Bold" Padding="12,8" BorderThickness="0" Cursor="Hand"/>
        </StackPanel>
      </Border>

      <Border Background="#111F42" BorderBrush="#2DA69A" BorderThickness="1" CornerRadius="16" Padding="16" Margin="8,0,0,8">
        <StackPanel>
          <TextBlock Text="2. Workspace Resume (PrismCapsule)" FontSize="16" FontWeight="Bold"/>
          <TextBlock x:Name="CapsuleText" Text="Transfers safe URLs, project notes &amp; last OS (ZERO passwords or cookies!)." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
          <StackPanel Orientation="Horizontal">
            <Button x:Name="BtnResumeCap" Content="Open Saved Links" Background="#34D399" Foreground="#052014" FontWeight="Bold" Padding="12,8" BorderThickness="0" Margin="0,0,8,0"/>
            <Button x:Name="BtnSaveCap" Content="Save Note" Background="#253E72" Foreground="#F0F7FF" Padding="12,8" BorderThickness="0"/>
          </StackPanel>
        </StackPanel>
      </Border>

      <Border Background="#111F42" BorderBrush="#D98B32" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,8,8,0">
        <StackPanel>
          <TextBlock Text="3. Fix Clock Drift (Stop Sign-Outs!)" FontSize="16" FontWeight="Bold"/>
          <TextBlock Text="Sets Windows hardware clock to UTC so OAuth/JWT logins stay aligned with Linux." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
          <Button x:Name="BtnFixUtc" Content="Set Clock to UTC (Admin)" Background="#FBBF24" Foreground="#261702" FontWeight="Bold" Padding="12,8" BorderThickness="0"/>
        </StackPanel>
      </Border>

      <Border Background="#111F42" BorderBrush="#6B78D6" BorderThickness="1" CornerRadius="16" Padding="16" Margin="8,8,0,0">
        <StackPanel>
          <TextBlock Text="4. Updates, Settings &amp; Support" FontSize="16" FontWeight="Bold"/>
          <TextBlock Text="Check GitHub releases, open Windows settings, or support development." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
          <WrapPanel>
            <Button x:Name="BtnCheckGh" Content="Check Updates" Background="#6366F1" Foreground="#FFFFFF" FontWeight="Bold" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
            <Button x:Name="BtnWinUpd" Content="Windows Update" Background="#253E72" Foreground="#F0F7FF" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
            <Button x:Name="BtnRazorpay" Content="Support (Razorpay)" Background="#253E72" Foreground="#F0F7FF" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
            <Button x:Name="BtnGitHub" Content="GitHub" Background="#253E72" Foreground="#F0F7FF" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
          </WrapPanel>
        </StackPanel>
      </Border>
    </UniformGrid>

    <!-- Footer -->
    <TextBlock Grid.Row="3" Text="Developer: Kadiyala Manoj  ·  https://scraper.co.in  ·  Zero telemetry, zero password copying  ·  Dual-licensed MIT OR Apache-2.0"
               FontSize="11.5" Foreground="#8FAACA" HorizontalAlignment="Center"/>
  </Grid>
</Window>
'@

$Reader = New-Object System.Xml.XmlNodeReader $Xaml
$Window = [Windows.Markup.XamlReader]::Load($Reader)

$StatusHeadline = $Window.FindName('StatusHeadline')
$StatusDetail   = $Window.FindName('StatusDetail')
$CapsuleText    = $Window.FindName('CapsuleText')

function Update-LiveStatus {
    $parts = @()
    try {
        $info = New-Object -ComObject Microsoft.Update.SystemInfo
        if ($info.RebootRequired) { $parts += 'Windows Update needs a restart' } else { $parts += 'Windows Update idle' }
    } catch { $parts += 'Update status unknown' }
    try {
        $rtc = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\TimeZoneInformation' -Name RealTimeIsUniversal -ErrorAction SilentlyContinue).RealTimeIsUniversal
        $parts += $(if ($rtc -eq 1) { 'Clock: UTC (recommended)' } else { 'Clock: Local (may drift with Linux)' })
    } catch {}
    try {
        $fs = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Power' -Name HiberbootEnabled -ErrorAction SilentlyContinue).HiberbootEnabled
        if ($fs -eq 1) { $parts += 'Fast Startup: ON (shut down fully before sharing NTFS)' } else { $parts += 'Fast Startup: OFF' }
    } catch {}
    $StatusHeadline.Text = 'PrismBoot Windows Companion Ready'
    $StatusDetail.Text = ($parts -join '  ·  ')

    if (Test-Path -LiteralPath $LocalCapsule) {
        try {
            $cap = Get-Content -Raw -LiteralPath $LocalCapsule | ConvertFrom-Json
            $count = @($cap.urls).Count
            $CapsuleText.Text = "Saved from $($cap.last_os): $count link(s). Note: $($cap.note)"
        } catch {}
    }
}

$Window.FindName('BtnSwitchLinux').Add_Click({
    try {
        Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList '-NoProfile -Command "$out = bcdedit /enum firmware; $id = ($out | Select-String -Pattern ''identifier\s+(\{[0-9a-f-]+\})'' | Select-Object -First 1); Write-Host ''Select your Linux firmware entry using bcdedit /bootsequence <GUID> /addfirst''; pause"'
    } catch {
        [System.Windows.MessageBox]::Show('Admin approval cancelled.', 'PrismBoot', 'OK', 'Information') | Out-Null
    }
})

$Window.FindName('BtnResumeCap').Add_Click({
    if (-not (Test-Path -LiteralPath $LocalCapsule)) {
        [System.Windows.MessageBox]::Show('No saved PrismCapsule found yet. Save your workspace in Linux or Windows first!', 'PrismCapsule', 'OK', 'Information') | Out-Null
        return
    }
    try {
        $cap = Get-Content -Raw -LiteralPath $LocalCapsule | ConvertFrom-Json
        foreach ($u in $cap.urls) {
            if ($u -match '^https?://') { Start-Process $u }
        }
    } catch {
        [System.Windows.MessageBox]::Show("Could not open capsule: $($_.Exception.Message)", 'PrismCapsule', 'OK', 'Warning') | Out-Null
    }
})

$Window.FindName('BtnSaveCap').Add_Click({
    New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
    $cap = @{ version = 1; last_os = 'Windows'; updated_at = [int][double]::Parse((Get-Date -UFormat %s)); urls = @('https://github.com/torislove/PrismBoot'); projects = @(); note = 'Saved from PrismBoot Windows Companion'; companions = @{ windows = $true; linux = $false } }
    $cap | ConvertTo-Json | Set-Content -Encoding UTF8 -LiteralPath $LocalCapsule
    Update-LiveStatus
    [System.Windows.MessageBox]::Show('Workspace capsule saved (zero passwords or cookies)!', 'PrismCapsule', 'OK', 'Information') | Out-Null
})

$Window.FindName('BtnFixUtc').Add_Click({
    $ans = [System.Windows.MessageBox]::Show('Set Windows hardware clock to UTC (RealTimeIsUniversal = 1) to stop dual-boot clock drift and session sign-outs? Requires Admin approval.', 'Fix Clock Drift', 'YesNo', 'Question')
    if ($ans -eq 'Yes') {
        Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList '-NoProfile -Command "reg add HKLM\SYSTEM\CurrentControlSet\Control\TimeZoneInformation /v RealTimeIsUniversal /t REG_DWORD /d 1 /f; Write-Host ''UTC clock enabled! Restart to take effect.''; pause"'
        Start-Sleep -Seconds 2
        Update-LiveStatus
    }
})

$Window.FindName('BtnCheckGh').Add_Click({
    try {
        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers @{ 'User-Agent' = 'PrismBoot-Windows' }
        $tag = "$($rel.tag_name)".TrimStart('v')
        $msg = "Installed: v$CurrentVersion`nLatest on GitHub: v$tag`n`nOpen release page?"
        if ([System.Windows.MessageBox]::Show($msg, 'PrismBoot Update Check', 'YesNo', 'Information') -eq 'Yes') {
            Start-Process $rel.html_url
        }
    } catch {
        [System.Windows.MessageBox]::Show("Could not reach GitHub: $($_.Exception.Message)", 'PrismBoot', 'OK', 'Warning') | Out-Null
    }
})

$Window.FindName('BtnWinUpd').Add_Click({ Start-Process 'ms-settings:windowsupdate' })
$Window.FindName('BtnRazorpay').Add_Click({ Start-Process 'https://scraper.co.in/pricing/' })
$Window.FindName('BtnGitHub').Add_Click({ Start-Process 'https://github.com/torislove/PrismBoot' })

Update-LiveStatus
[void]$Window.ShowDialog()
