# PrismBoot Native Graphical Windows Companion (Built-in WPF — Zero Extra Downloads!)
# Matches the 3D Liquid-Glass Linux app 1:1 with:
# - Animated Indian tricolor ribbon & dedicated Developer & India page (Kadiyala Manoj · scraper.co.in)
# - Live GitHub Releases panel & direct update checker
# - Direct Windows <-> Linux PrismCapsule bridge (editable note & safe URLs; ZERO secrets!)
# - Friendly first-run install prompt (explicit choice; zero silent installs)
# - Interactive Switch-to-Linux firmware entry picker (bcdedit /bootsequence)
# - 1-click UTC hardware clock fix (stops dual-boot session logouts!)
# - Windows Update / CBS & Fast Startup safety checks
# Dual-licensed MIT OR Apache-2.0 · Strict AS-IS Experimental policy · Made with love in India (scraper.co.in)

Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase

$ErrorActionPreference = 'Stop'
$Repo = 'torislove/PrismBoot'
$CurrentVersion = '0.6.0'
$InstallDir = Join-Path $env:LOCALAPPDATA 'PrismBoot'
$LocalCapsule = Join-Path $InstallDir 'capsule.json'
$InstalledMarker = Join-Path $InstallDir '.installed'

function Test-IsInstalled {
    return (Test-Path -LiteralPath $InstalledMarker)
}

function Show-InstallPrompt {
    if (Test-IsInstalled) { return }
    $msg = "Welcome to PrismBoot by Kadiyala Manoj (scraper.co.in)!`n`n" +
           "Installing PrismBoot Companion on Windows gives you:`n" +
           "  - 1-click switch back to Linux (Ubuntu, Fedora, Debian, Arch...)`n" +
           "  - Resume your links and notes from Linux (PrismCapsule)`n" +
           "  - Fix clock drift (stops random app/OAuth sign-outs!)`n" +
           "  - Fast Startup and Windows Update safety warnings`n" +
           "  - Live GitHub release checks and verified updates`n`n" +
           "Install to your Desktop and Start Menu now?`n" +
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
                    $lnk.Description = 'PrismBoot Windows Companion by Kadiyala Manoj (scraper.co.in)'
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
        Title="PrismBoot — by Kadiyala Manoj (scraper.co.in)" Height="750" Width="960"
        WindowStartupLocation="CenterScreen" Background="#050B1C" Foreground="#F2F8FF"
        FontFamily="Segoe UI">
  <Window.Triggers>
    <EventTrigger RoutedEvent="Window.Loaded">
      <BeginStoryboard>
        <Storyboard RepeatBehavior="Forever" AutoReverse="True">
          <DoubleAnimation Storyboard.TargetName="TriShift" Storyboard.TargetProperty="X"
                           From="-260" To="260" Duration="0:0:5"/>
        </Storyboard>
      </BeginStoryboard>
    </EventTrigger>
  </Window.Triggers>

  <DockPanel>
    <!-- Animated Flowing Indian Tricolor Top Ribbon -->
    <Border DockPanel.Dock="Top" Height="5" ClipToBounds="True">
      <Rectangle Width="1600" Height="5" HorizontalAlignment="Center">
        <Rectangle.RenderTransform>
          <TranslateTransform x:Name="TriShift" X="0"/>
        </Rectangle.RenderTransform>
        <Rectangle.Fill>
          <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
            <GradientStop Color="#FF9933" Offset="0.0"/>
            <GradientStop Color="#FFFFFF" Offset="0.22"/>
            <GradientStop Color="#138808" Offset="0.44"/>
            <GradientStop Color="#FF9933" Offset="0.66"/>
            <GradientStop Color="#FFFFFF" Offset="0.82"/>
            <GradientStop Color="#138808" Offset="1.0"/>
          </LinearGradientBrush>
        </Rectangle.Fill>
      </Rectangle>
    </Border>

    <Grid Margin="20,14,20,14">
      <Grid.RowDefinitions>
        <RowDefinition Height="Auto"/>
        <RowDefinition Height="*"/>
        <RowDefinition Height="Auto"/>
      </Grid.RowDefinitions>

      <!-- Header -->
      <Border Grid.Row="0" Background="#122146" BorderBrush="#3A5F9E" BorderThickness="1" CornerRadius="16" Padding="18,12" Margin="0,0,0,12">
        <DockPanel>
          <StackPanel DockPanel.Dock="Left">
            <TextBlock Text="PRISMBOOT v0.6" FontSize="22" FontWeight="Bold" Foreground="#FFFFFF"/>
            <TextBlock Text="by Kadiyala Manoj  |  scraper.co.in  |  MIT OR Apache-2.0  |  Experimental AS-IS" FontSize="12" Foreground="#FFDCA3"/>
          </StackPanel>
          <Border DockPanel.Dock="Right" Background="#1D2F57" BorderBrush="#FF9933" BorderThickness="1" CornerRadius="14" Padding="14,6" VerticalAlignment="Center">
            <TextBlock Text="Made with love in India  |  scraper.co.in" FontSize="12" FontWeight="SemiBold" Foreground="#FFF6E5"/>
          </Border>
        </DockPanel>
      </Border>

      <!-- 3-Tab Native Experience -->
      <TabControl Grid.Row="1" x:Name="MainTabs" Background="Transparent" BorderThickness="0" Foreground="#F2F8FF">
        <!-- TAB 1: HOME -->
        <TabItem Header="  Home  " FontSize="14" FontWeight="SemiBold" Background="#13254E" Foreground="#0B1633">
          <ScrollViewer VerticalScrollBarVisibility="Auto" Padding="0,12,0,0">
            <StackPanel>
              <Border Background="#142652" BorderBrush="#4C86C8" BorderThickness="1" CornerRadius="16" Padding="18,14" Margin="0,0,0,14">
                <StackPanel>
                  <TextBlock x:Name="StatusHeadline" Text="Checking Windows, clock, Fast Startup and Linux entries..." FontSize="17" FontWeight="SemiBold" Foreground="#E9F4FF"/>
                  <TextBlock x:Name="StatusDetail" Text="" FontSize="13" Foreground="#B5CEE8" Margin="0,5,0,0" TextWrapping="Wrap"/>
                </StackPanel>
              </Border>

              <UniformGrid Columns="2">
                <Border Background="#111F42" BorderBrush="#3864A8" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,0,8,10">
                  <StackPanel>
                    <TextBlock Text="1. Switch to Linux Next Reboot" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF"/>
                    <TextBlock Text="Inspects UEFI firmware entries with bcdedit and helps set a safe one-time boot to Ubuntu, Fedora, Debian, or Arch." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
                    <Button x:Name="BtnSwitchLinux" Content="Pick Linux Entry (Admin)" Background="#38BDF8" Foreground="#06213C" FontWeight="Bold" Padding="12,8" BorderThickness="0" Cursor="Hand"/>
                  </StackPanel>
                </Border>

                <Border Background="#111F42" BorderBrush="#2DA69A" BorderThickness="1" CornerRadius="16" Padding="16" Margin="8,0,0,10">
                  <StackPanel>
                    <TextBlock Text="2. Cross-OS Workspace (PrismCapsule)" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF"/>
                    <TextBlock x:Name="CapsuleText" Text="Share safe URLs and notes with Linux (ZERO passwords or cookies!)." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
                    <StackPanel Orientation="Horizontal">
                      <Button x:Name="BtnResumeCap" Content="Open Saved Links" Background="#34D399" Foreground="#052014" FontWeight="Bold" Padding="12,8" BorderThickness="0" Margin="0,0,8,0"/>
                      <Button x:Name="BtnGotoBridge" Content="Edit &amp; GitHub" Background="#253E72" Foreground="#F0F7FF" Padding="12,8" BorderThickness="0"/>
                    </StackPanel>
                  </StackPanel>
                </Border>

                <Border Background="#111F42" BorderBrush="#D98B32" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,6,8,0">
                  <StackPanel>
                    <TextBlock Text="3. Fix Clock Drift (Stop Sign-Outs!)" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF"/>
                    <TextBlock Text="Sets Windows hardware clock to UTC so OAuth/JWT logins stay aligned with Linux." FontSize="12.5" Foreground="#B8D0EC" TextWrapping="Wrap" Margin="0,6,0,12"/>
                    <StackPanel Orientation="Horizontal">
                      <Button x:Name="BtnFixUtc" Content="Set Clock to UTC (Admin)" Background="#FBBF24" Foreground="#261702" FontWeight="Bold" Padding="12,8" BorderThickness="0" Margin="0,0,8,0"/>
                      <Button x:Name="BtnWinUpd" Content="Windows Update" Background="#253E72" Foreground="#F0F7FF" Padding="10,8" BorderThickness="0"/>
                    </StackPanel>
                  </StackPanel>
                </Border>

                <Border Background="#111F42" BorderBrush="#FF9933" BorderThickness="1" CornerRadius="16" Padding="16" Margin="8,6,0,0">
                  <StackPanel>
                    <TextBlock Text="4. Developer, India &amp; Support" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF"/>
                    <TextBlock Text="Built with love in India by Kadiyala Manoj (scraper.co.in). Free &amp; open source forever." FontSize="12.5" Foreground="#FFDCA3" TextWrapping="Wrap" Margin="0,6,0,12"/>
                    <WrapPanel>
                      <Button x:Name="BtnGotoDev" Content="Developer &amp; India" Background="#FF9933" Foreground="#231102" FontWeight="Bold" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
                      <Button x:Name="BtnRazorpay" Content="Razorpay Support" Background="#253E72" Foreground="#F0F7FF" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
                      <Button x:Name="BtnWebsite" Content="scraper.co.in" Background="#253E72" Foreground="#F0F7FF" Padding="10,7" BorderThickness="0" Margin="0,0,6,6"/>
                    </WrapPanel>
                  </StackPanel>
                </Border>
              </UniformGrid>
            </StackPanel>
          </ScrollViewer>
        </TabItem>

        <!-- TAB 2: CROSS-OS & GITHUB -->
        <TabItem Header="  Cross-OS &amp; GitHub  " FontSize="14" FontWeight="SemiBold" Background="#13254E" Foreground="#0B1633">
          <ScrollViewer VerticalScrollBarVisibility="Auto" Padding="0,12,0,0">
            <StackPanel>
              <Border Background="#111F42" BorderBrush="#2DA69A" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,0,0,12">
                <StackPanel>
                  <TextBlock Text="PrismCapsule — Windows to Linux Bridge (Zero Secrets)" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF"/>
                  <TextBlock Text="Note for your next OS (never paste passwords, API keys, or tokens):" FontSize="12.5" Foreground="#B8D0EC" Margin="0,8,0,4"/>
                  <TextBox x:Name="CapNoteBox" Background="#071026" Foreground="#F2F8FF" BorderBrush="#3C68A6" Padding="8,6" Text="Saved from PrismBoot Windows App"/>
                  <TextBlock Text="Safe links (one https:// URL per line):" FontSize="12.5" Foreground="#B8D0EC" Margin="0,8,0,4"/>
                  <TextBox x:Name="CapUrlsBox" Background="#071026" Foreground="#F2F8FF" BorderBrush="#3C68A6" Padding="8,6" AcceptsReturn="True" Height="76" Text="https://github.com/torislove/PrismBoot&#x0a;https://scraper.co.in"/>
                  <StackPanel Orientation="Horizontal" Margin="0,10,0,0">
                    <Button x:Name="BtnSaveCap" Content="Save Workspace Capsule" Background="#34D399" Foreground="#052014" FontWeight="Bold" Padding="12,8" BorderThickness="0" Margin="0,0,8,0"/>
                    <Button x:Name="BtnResumeCap2" Content="Open Saved Links" Background="#253E72" Foreground="#F0F7FF" Padding="12,8" BorderThickness="0"/>
                  </StackPanel>
                </StackPanel>
              </Border>

              <Border Background="#111F42" BorderBrush="#6366F1" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,0,0,12">
                <StackPanel>
                  <TextBlock Text="GitHub Live Releases (torislove/PrismBoot)" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF"/>
                  <TextBlock x:Name="GhSummary" Text="Click Check GitHub Now to compare with latest release." FontSize="13" Foreground="#B8D0EC" Margin="0,6,0,8" TextWrapping="Wrap"/>
                  <TextBox x:Name="GhNotes" IsReadOnly="True" TextWrapping="Wrap" VerticalScrollBarVisibility="Auto" Height="110" Background="#071026" Foreground="#D4E8FF" BorderBrush="#3C68A6" Padding="8"/>
                  <WrapPanel Margin="0,10,0,0">
                    <Button x:Name="BtnCheckGh" Content="Check GitHub Now" Background="#6366F1" Foreground="#FFFFFF" FontWeight="Bold" Padding="12,8" BorderThickness="0" Margin="0,0,8,0"/>
                    <Button x:Name="BtnGitHub" Content="Open Releases Page" Background="#253E72" Foreground="#F0F7FF" Padding="12,8" BorderThickness="0" Margin="0,0,8,0"/>
                  </WrapPanel>
                </StackPanel>
              </Border>

              <Border Background="#111F42" BorderBrush="#3864A8" BorderThickness="1" CornerRadius="16" Padding="14">
                <StackPanel>
                  <TextBlock Text="Linux One-Line Installer (for Ubuntu, Debian, Fedora, Arch, Mint...)" FontSize="13.5" FontWeight="Bold" Foreground="#E9F4FF"/>
                  <TextBox IsReadOnly="True" Background="#071026" Foreground="#9BE7FF" BorderBrush="#3864A8" Padding="8,6" Margin="0,6,0,0"
                           Text="curl -fsSL https://raw.githubusercontent.com/torislove/PrismBoot/main/install.sh | bash"/>
                </StackPanel>
              </Border>
            </StackPanel>
          </ScrollViewer>
        </TabItem>

        <!-- TAB 3: DEVELOPER & INDIA -->
        <TabItem Header="  Developer &amp; India  " FontSize="14" FontWeight="SemiBold" Background="#3B2714" Foreground="#0B1633">
          <ScrollViewer VerticalScrollBarVisibility="Auto" Padding="0,12,0,0">
            <StackPanel>
              <Border Background="#1D2246" BorderBrush="#FF9933" BorderThickness="2" CornerRadius="18" Padding="22,18" Margin="0,0,0,12">
                <StackPanel>
                  <TextBlock Text="Kadiyala Manoj" FontSize="28" FontWeight="Bold" Foreground="#FFFFFF"/>
                  <TextBlock Text="Made with love in India  |  https://scraper.co.in  |  Creator of PrismBoot" FontSize="14.5" FontWeight="SemiBold" Foreground="#FFDCA3" Margin="0,4,0,8"/>
                  <TextBlock Text="I built PrismBoot so every dual-boot and multi-boot user on Windows and Linux gets a fast, gorgeous, safe bootloader — free and open source for everyone." FontSize="13.5" Foreground="#DCEBFF" TextWrapping="Wrap"/>
                  <WrapPanel Margin="0,14,0,0">
                    <Button x:Name="BtnDevRazorpay" Content="Support via Razorpay (scraper.co.in)" Background="#FF9933" Foreground="#231102" FontWeight="Bold" Padding="14,9" BorderThickness="0" Margin="0,0,8,6"/>
                    <Button x:Name="BtnDevSite" Content="Visit scraper.co.in" Background="#38BDF8" Foreground="#06213C" FontWeight="Bold" Padding="14,9" BorderThickness="0" Margin="0,0,8,6"/>
                    <Button x:Name="BtnDevContact" Content="Contact Developer" Background="#253E72" Foreground="#F0F7FF" Padding="12,9" BorderThickness="0" Margin="0,0,8,6"/>
                    <Button x:Name="BtnDevGitHub" Content="Star on GitHub" Background="#253E72" Foreground="#F0F7FF" Padding="12,9" BorderThickness="0" Margin="0,0,8,6"/>
                  </WrapPanel>
                </StackPanel>
              </Border>

              <Border Background="#111F42" BorderBrush="#3864A8" BorderThickness="1" CornerRadius="16" Padding="16" Margin="0,0,0,12">
                <StackPanel>
                  <TextBlock Text="Problems We Solve -&gt; PrismBoot Solutions" FontSize="16" FontWeight="Bold" Foreground="#FFFFFF" Margin="0,0,0,8"/>
                  <TextBlock Text="1. Windows updates hide Linux  -&gt;  CRC32-verified update guard (state.bin) keeps fallback safe." FontSize="13" Foreground="#DCEBFF" Margin="0,2"/>
                  <TextBlock Text="2. Double GRUB menus  -&gt;  Hidden 0s handoff (Shift/Esc always opens recovery GRUB)." FontSize="13" Foreground="#DCEBFF" Margin="0,2"/>
                  <TextBlock Text="3. Clock drift sign-outs  -&gt;  1-click UTC hardware clock alignment across Windows &amp; Linux." FontSize="13" Foreground="#DCEBFF" Margin="0,2"/>
                  <TextBlock Text="4. Slow/blurry boot screen  -&gt;  Adaptive 60/30/20 Hz Liquid-Glass C engine + HiDPI icons + India tricolor." FontSize="13" Foreground="#DCEBFF" Margin="0,2"/>
                  <TextBlock Text="5. Browser locking on Linux  -&gt;  True native GTK 3 + WebKit2 desktop window (zero browser conflict)." FontSize="13" Foreground="#DCEBFF" Margin="0,2"/>
                  <TextBlock Text="6. Losing workspace on OS switch  -&gt;  Zero-secret PrismCapsule links &amp; notes (no passwords/cookies)." FontSize="13" Foreground="#DCEBFF" Margin="0,2"/>
                </StackPanel>
              </Border>

              <Border Background="#111F42" BorderBrush="#138808" BorderThickness="1" CornerRadius="16" Padding="16">
                <StackPanel>
                  <TextBlock Text="Open Invitation &amp; Honest Policy" FontSize="15" FontWeight="Bold" Foreground="#9CF5B4"/>
                  <TextBlock Text="Anyone can modify, improve, share, or fork PrismBoot at github.com/torislove/PrismBoot. Contact: support@scraper.co.in" FontSize="13" Foreground="#DCEBFF" TextWrapping="Wrap" Margin="0,6,0,4"/>
                  <TextBlock Text="Dual-licensed MIT OR Apache-2.0. Strict AS-IS Experimental policy (no warranty, no liability). Zero telemetry, zero password or cookie copying." FontSize="12.5" Foreground="#A9C4E4" TextWrapping="Wrap"/>
                </StackPanel>
              </Border>
            </StackPanel>
          </ScrollViewer>
        </TabItem>
      </TabControl>

      <!-- Footer -->
      <TextBlock Grid.Row="2" Margin="0,10,0,0"
                 Text="Made with love in India  |  Developer: Kadiyala Manoj  |  https://scraper.co.in  |  Razorpay: scraper.co.in/pricing/  |  MIT OR Apache-2.0"
                 FontSize="11.5" Foreground="#B8D0EC" HorizontalAlignment="Center"/>
    </Grid>
  </DockPanel>
</Window>
'@

$Reader = New-Object System.Xml.XmlNodeReader $Xaml
$Window = [Windows.Markup.XamlReader]::Load($Reader)

$MainTabs       = $Window.FindName('MainTabs')
$StatusHeadline = $Window.FindName('StatusHeadline')
$StatusDetail   = $Window.FindName('StatusDetail')
$CapsuleText    = $Window.FindName('CapsuleText')
$CapNoteBox     = $Window.FindName('CapNoteBox')
$CapUrlsBox     = $Window.FindName('CapUrlsBox')
$GhSummary      = $Window.FindName('GhSummary')
$GhNotes        = $Window.FindName('GhNotes')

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
    $StatusHeadline.Text = "PrismBoot v$CurrentVersion Windows Companion Ready"
    $StatusDetail.Text = ($parts -join '  |  ')

    if (Test-Path -LiteralPath $LocalCapsule) {
        try {
            $cap = Get-Content -Raw -LiteralPath $LocalCapsule | ConvertFrom-Json
            $count = @($cap.urls).Count
            $CapsuleText.Text = "Saved from $($cap.last_os): $count link(s). Note: $($cap.note)"
            if ($cap.note) { $CapNoteBox.Text = "$($cap.note)" }
            if ($cap.urls) { $CapUrlsBox.Text = ($cap.urls -join "`r`n") }
        } catch {}
    }
}

function Invoke-GitHubCheck {
    try {
        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers @{ 'User-Agent' = "PrismBoot-Windows/$CurrentVersion" }
        $tag = "$($rel.tag_name)".TrimStart('v')
        $date = "$($rel.published_at)"
        if ($date.Length -gt 10) { $date = $date.Substring(0, 10) }
        $state = $(if ($tag -eq $CurrentVersion) { 'Up to date!' } else { "Update available: v$tag" })
        $GhSummary.Text = "Installed: v$CurrentVersion  |  Latest: v$tag ($date)  |  $state"
        $GhNotes.Text = "$($rel.name)`r`n`r`n$($rel.body)"
        return $rel
    } catch {
        $GhSummary.Text = "Could not reach GitHub: $($_.Exception.Message)"
        return $null
    }
}

$Window.FindName('BtnSwitchLinux').Add_Click({
    try {
        $cmd = 'Write-Host "=== UEFI Firmware Entries ===" -ForegroundColor Cyan; bcdedit /enum firmware; Write-Host ""; Write-Host "Copy a Linux GUID above and run:" -ForegroundColor Yellow; Write-Host "  bcdedit /bootsequence {GUID} /addfirst" -ForegroundColor Green; pause'
        Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList "-NoProfile -Command `"$cmd`""
    } catch {
        [System.Windows.MessageBox]::Show('Admin approval cancelled.', 'PrismBoot', 'OK', 'Information') | Out-Null
    }
})

$OpenSavedLinks = {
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
}
$Window.FindName('BtnResumeCap').Add_Click($OpenSavedLinks)
$Window.FindName('BtnResumeCap2').Add_Click($OpenSavedLinks)

$Window.FindName('BtnSaveCap').Add_Click({
    $note = "$($CapNoteBox.Text)".Trim()
    $rawUrls = @("$($CapUrlsBox.Text)" -split "`r?`n" | ForEach-Object { $_.Trim() } | Where-Object { $_ -match '^https?://' })
    # Basic secret guard matching Linux PrismCapsule
    if ($note -match '(?i)(password\s*[:=]|bearer\s+|sk-[A-Za-z0-9]{10,}|ghp_[A-Za-z0-9]{10,}|BEGIN .*PRIVATE KEY)') {
        [System.Windows.MessageBox]::Show('Blocked: never put passwords, API keys, or tokens in PrismCapsule!', 'Security Guard', 'OK', 'Warning') | Out-Null
        return
    }
    New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
    $cap = @{ version = 1; last_os = 'Windows'; updated_at = [int][double]::Parse((Get-Date -UFormat %s)); urls = $rawUrls; projects = @(); note = $note; companions = @{ windows = $true; linux = $false } }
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

$Window.FindName('BtnCheckGh').Add_Click({ Invoke-GitHubCheck | Out-Null })
$Window.FindName('BtnGotoBridge').Add_Click({ $MainTabs.SelectedIndex = 1; Invoke-GitHubCheck | Out-Null })
$Window.FindName('BtnGotoDev').Add_Click({ $MainTabs.SelectedIndex = 2 })

$Window.FindName('BtnWinUpd').Add_Click({ Start-Process 'ms-settings:windowsupdate' })
$Window.FindName('BtnRazorpay').Add_Click({ Start-Process 'https://scraper.co.in/pricing/' })
$Window.FindName('BtnWebsite').Add_Click({ Start-Process 'https://scraper.co.in' })
$Window.FindName('BtnGitHub').Add_Click({ Start-Process 'https://github.com/torislove/PrismBoot/releases' })
$Window.FindName('BtnDevRazorpay').Add_Click({ Start-Process 'https://scraper.co.in/pricing/' })
$Window.FindName('BtnDevSite').Add_Click({ Start-Process 'https://scraper.co.in' })
$Window.FindName('BtnDevContact').Add_Click({ Start-Process 'https://scraper.co.in/contact/' })
$Window.FindName('BtnDevGitHub').Add_Click({ Start-Process 'https://github.com/torislove/PrismBoot' })

Update-LiveStatus
[void]$Window.ShowDialog()
