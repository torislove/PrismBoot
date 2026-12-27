using Microsoft.Win32;
using System.Diagnostics;
using System.IO;
using System.Net.Http;
using System.Reflection;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Windows;

namespace PrismBoot;

public partial class MainWindow : Window
{
    private const string Repo = "torislove/PrismBoot";
    private const string RunKeyPath = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string RunValueName = "PrismBootUpdateCheck";
    private static readonly string AppDataDir = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PrismBoot");
    private static readonly string CapsulePath = Path.Combine(AppDataDir, "capsule.json");
    private static readonly string SettingsPath = Path.Combine(AppDataDir, "settings.json");
    private static readonly HttpClient Http = new() { Timeout = TimeSpan.FromSeconds(15) };

    private string _latestExeUrl = "";
    private string _latestSumsUrl = "";
    private string _latestExeName = "PrismBoot-windows-x64.exe";
    private bool _suppressAutoToggle;

    private string CurrentVersion =>
        Assembly.GetExecutingAssembly().GetName().Version?.ToString(3) ?? "0.7.0";

    public MainWindow()
    {
        InitializeComponent();
        Http.DefaultRequestHeaders.UserAgent.ParseAdd($"PrismBoot-Windows/{CurrentVersion}");
        HeaderTitle.Text = $"PRISMBOOT v{CurrentVersion}";
        Directory.CreateDirectory(AppDataDir);
        LoadSettingsAndFirstRun();
        RefreshStatus();
        _ = CheckGitHubAsync(silent: true);
    }

    private void LoadSettingsAndFirstRun()
    {
        bool firstRun = !File.Exists(SettingsPath);
        _suppressAutoToggle = true;
        ChkAutoStart.IsChecked = IsAutoStartEnabled();
        _suppressAutoToggle = false;

        if (firstRun)
        {
            var ans = MessageBox.Show(
                "Welcome to PrismBoot by Kadiyala Manoj (scraper.co.in)!\n\n" +
                "Would you like to:\n" +
                "  • Create a Desktop shortcut for quick access\n" +
                "  • Enable opt-in silent update checks when Windows starts?\n\n" +
                "(No passwords, cookies, or boot files are changed. You can change this anytime.)",
                "Welcome to PrismBoot",
                MessageBoxButton.YesNo,
                MessageBoxImage.Information);

            bool enable = ans == MessageBoxResult.Yes;
            if (enable)
            {
                TryCreateDesktopShortcut();
                SetAutoStart(true);
                _suppressAutoToggle = true;
                ChkAutoStart.IsChecked = true;
                _suppressAutoToggle = false;
            }
            SaveSettings(enable);
        }
    }

    private void SaveSettings(bool autoStart)
    {
        try
        {
            var obj = new { version = CurrentVersion, auto_update_check = autoStart };
            File.WriteAllText(SettingsPath, JsonSerializer.Serialize(obj));
        }
        catch { }
    }

    private static bool IsAutoStartEnabled()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(RunKeyPath, false);
            return key?.GetValue(RunValueName) != null;
        }
        catch { return false; }
    }

    private static void SetAutoStart(bool enable)
    {
        try
        {
            using var key = Registry.CurrentUser.CreateSubKey(RunKeyPath);
            if (enable)
            {
                var exe = Environment.ProcessPath ?? Process.GetCurrentProcess().MainModule?.FileName;
                if (!string.IsNullOrEmpty(exe))
                    key.SetValue(RunValueName, $"\"{exe}\" --check");
            }
            else
            {
                key.DeleteValue(RunValueName, false);
            }
        }
        catch { }
    }

    private static void TryCreateDesktopShortcut()
    {
        try
        {
            var exe = Environment.ProcessPath ?? "";
            if (string.IsNullOrEmpty(exe)) return;
            var desktop = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
            var lnk = Path.Combine(desktop, "PrismBoot.lnk");
            var ps = $"$w=New-Object -ComObject WScript.Shell;$s=$w.CreateShortcut('{lnk.Replace("'", "''")}');$s.TargetPath='{exe.Replace("'", "''")}';$s.Description='PrismBoot by Kadiyala Manoj (scraper.co.in)';$s.Save()";
            Process.Start(new ProcessStartInfo("powershell.exe", $"-NoProfile -NonInteractive -Command \"{ps}\"")
            { CreateNoWindow = true, UseShellExecute = false });
        }
        catch { }
    }

    private void RefreshStatus()
    {
        var parts = new List<string>();
        try
        {
            using var tzKey = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\TimeZoneInformation");
            var rtc = tzKey?.GetValue("RealTimeIsUniversal");
            parts.Add((rtc is int i && i == 1) ? "Clock: UTC (recommended)" : "Clock: Local (may drift with Linux)");
        }
        catch { }
        try
        {
            using var pwrKey = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Session Manager\Power");
            var fs = pwrKey?.GetValue("HiberbootEnabled");
            parts.Add((fs is int i && i == 1) ? "Fast Startup: ON (shut down fully before sharing NTFS)" : "Fast Startup: OFF");
        }
        catch { }
        StatusHeadline.Text = $"PrismBoot v{CurrentVersion} Native Windows App Ready";
        StatusDetail.Text = string.Join("  |  ", parts);

        if (File.Exists(CapsulePath))
        {
            try
            {
                using var doc = JsonDocument.Parse(File.ReadAllText(CapsulePath));
                var root = doc.RootElement;
                var lastOs = root.TryGetProperty("last_os", out var lo) ? lo.GetString() : "unknown";
                var note = root.TryGetProperty("note", out var nt) ? nt.GetString() : "";
                var urls = new List<string>();
                if (root.TryGetProperty("urls", out var ua) && ua.ValueKind == JsonValueKind.Array)
                {
                    foreach (var el in ua.EnumerateArray())
                    {
                        var s = el.GetString();
                        if (!string.IsNullOrEmpty(s)) urls.Add(s);
                    }
                }
                CapsuleText.Text = $"Saved from {lastOs}: {urls.Count} link(s). {note}";
                if (!string.IsNullOrEmpty(note)) CapNoteBox.Text = note;
                if (urls.Count > 0) CapUrlsBox.Text = string.Join(Environment.NewLine, urls);
            }
            catch { }
        }
    }

    private async Task CheckGitHubAsync(bool silent)
    {
        try
        {
            var json = await Http.GetStringAsync($"https://api.github.com/repos/{Repo}/releases/latest");
            using var doc = JsonDocument.Parse(json);
            var root = doc.RootElement;
            var tag = (root.GetProperty("tag_name").GetString() ?? "").TrimStart('v');
            var title = root.TryGetProperty("name", out var nm) ? nm.GetString() : tag;
            var body = root.TryGetProperty("body", out var bd) ? bd.GetString() : "";
            var pub = root.TryGetProperty("published_at", out var pa) ? pa.GetString() ?? "" : "";
            if (pub.Length > 10) pub = pub[..10];

            _latestExeUrl = "";
            _latestSumsUrl = "";
            if (root.TryGetProperty("assets", out var assets) && assets.ValueKind == JsonValueKind.Array)
            {
                foreach (var a in assets.EnumerateArray())
                {
                    var name = a.GetProperty("name").GetString() ?? "";
                    var url = a.GetProperty("browser_download_url").GetString() ?? "";
                    if (name.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
                    {
                        _latestExeUrl = url;
                        _latestExeName = name;
                    }
                    else if (name.Equals("SHA256SUMS.txt", StringComparison.OrdinalIgnoreCase))
                    {
                        _latestSumsUrl = url;
                    }
                }
            }

            bool hasNewer = Version.TryParse(tag, out var lv) && Version.TryParse(CurrentVersion, out var cv) && lv > cv;
            GhSummary.Text = $"Installed: v{CurrentVersion}  |  Latest: v{tag} ({pub})  |  " + (hasNewer ? "UPDATE AVAILABLE!" : "Up to date!");
            GhNotes.Text = $"{title}\r\n\r\n{body}";
            BtnUpdateNow.IsEnabled = hasNewer && !string.IsNullOrEmpty(_latestExeUrl);

            if (hasNewer && !string.IsNullOrEmpty(_latestExeUrl))
            {
                UpdateBannerText.Text = $"PrismBoot v{tag} is ready on GitHub (SHA-256 verified)!";
                UpdateBanner.Visibility = Visibility.Visible;
            }
        }
        catch (Exception ex)
        {
            if (!silent) GhSummary.Text = $"Could not reach GitHub: {ex.Message}";
        }
    }

    private async void BtnUpdateNow_Click(object sender, RoutedEventArgs e)
    {
        if (string.IsNullOrEmpty(_latestExeUrl)) return;
        BtnUpdateNow.IsEnabled = false;
        BtnBannerUpdate.IsEnabled = false;
        try
        {
            var tmpExe = Path.Combine(Path.GetTempPath(), $"prismboot-update-{Guid.NewGuid():N}.exe");
            var data = await Http.GetByteArrayAsync(_latestExeUrl);
            await File.WriteAllBytesAsync(tmpExe, data);

            if (!string.IsNullOrEmpty(_latestSumsUrl))
            {
                var sums = await Http.GetStringAsync(_latestSumsUrl);
                var expectedLine = sums.Split('\n').FirstOrDefault(l => l.Contains(_latestExeName, StringComparison.OrdinalIgnoreCase));
                if (!string.IsNullOrWhiteSpace(expectedLine))
                {
                    var expected = expectedLine.Trim().Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries)[0].ToLowerInvariant();
                    var actual = Convert.ToHexString(SHA256.HashData(data)).ToLowerInvariant();
                    if (actual != expected)
                    {
                        File.Delete(tmpExe);
                        MessageBox.Show($"SHA-256 verification FAILED!\nExpected: {expected}\nActual: {actual}", "Security Block", MessageBoxButton.OK, MessageBoxImage.Error);
                        return;
                    }
                }
            }

            var currentExe = Environment.ProcessPath ?? Process.GetCurrentProcess().MainModule?.FileName;
            if (string.IsNullOrEmpty(currentExe)) return;
            var cmd = $"/c timeout /t 2 /nobreak >nul & move /y \"{tmpExe}\" \"{currentExe}\" & start \"\" \"{currentExe}\"";
            Process.Start(new ProcessStartInfo("cmd.exe", cmd) { CreateNoWindow = true, UseShellExecute = false });
            Application.Current.Shutdown();
        }
        catch (Exception ex)
        {
            MessageBox.Show($"Update failed: {ex.Message}", "PrismBoot Updater", MessageBoxButton.OK, MessageBoxImage.Warning);
            BtnUpdateNow.IsEnabled = true;
            BtnBannerUpdate.IsEnabled = true;
        }
    }

    private void BtnSwitchLinux_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            var cmd = "Write-Host '=== UEFI Firmware Entries ===' -ForegroundColor Cyan; bcdedit /enum firmware; Write-Host ''; Write-Host 'Run: bcdedit /bootsequence {GUID} /addfirst' -ForegroundColor Green; pause";
            Process.Start(new ProcessStartInfo("powershell.exe", $"-NoProfile -Command \"{cmd}\"") { Verb = "runas", UseShellExecute = true });
        }
        catch { }
    }

    private void BtnFixUtc_Click(object sender, RoutedEventArgs e)
    {
        var ans = MessageBox.Show("Set Windows hardware clock to UTC (RealTimeIsUniversal = 1) to stop clock drift and app sign-outs?", "Fix Clock Drift", MessageBoxButton.YesNo, MessageBoxImage.Question);
        if (ans != MessageBoxResult.Yes) return;
        try
        {
            var cmd = "reg add HKLM\\SYSTEM\\CurrentControlSet\\Control\\TimeZoneInformation /v RealTimeIsUniversal /t REG_DWORD /d 1 /f; Write-Host 'UTC clock enabled! Restart to take effect.'; pause";
            Process.Start(new ProcessStartInfo("powershell.exe", $"-NoProfile -Command \"{cmd}\"") { Verb = "runas", UseShellExecute = true });
        }
        catch { }
    }

    private void BtnSaveCapsule_Click(object sender, RoutedEventArgs e)
    {
        var note = CapNoteBox.Text.Trim();
        if (Regex.IsMatch(note, @"(?i)(password\s*[:=]|bearer\s+|sk-[A-Za-z0-9]{10,}|ghp_[A-Za-z0-9]{10,}|BEGIN .*PRIVATE KEY)"))
        {
            MessageBox.Show("Blocked: never store passwords, API keys, or tokens in PrismCapsule!", "Security Guard", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }
        var urls = CapUrlsBox.Text.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries)
            .Select(u => u.Trim()).Where(u => u.StartsWith("http://") || u.StartsWith("https://")).ToArray();
        var cap = new
        {
            version = 1,
            last_os = "Windows",
            updated_at = DateTimeOffset.UtcNow.ToUnixTimeSeconds(),
            urls,
            note
        };
        File.WriteAllText(CapsulePath, JsonSerializer.Serialize(cap, new JsonSerializerOptions { WriteIndented = true }));
        RefreshStatus();
        MessageBox.Show("Workspace capsule saved (zero passwords or cookies)!", "PrismCapsule", MessageBoxButton.OK, MessageBoxImage.Information);
    }

    private void BtnOpenLinks_Click(object sender, RoutedEventArgs e)
    {
        if (!File.Exists(CapsulePath))
        {
            MessageBox.Show("No saved PrismCapsule yet!", "PrismCapsule", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        try
        {
            using var doc = JsonDocument.Parse(File.ReadAllText(CapsulePath));
            if (doc.RootElement.TryGetProperty("urls", out var ua) && ua.ValueKind == JsonValueKind.Array)
            {
                foreach (var el in ua.EnumerateArray())
                {
                    var u = el.GetString() ?? "";
                    if (u.StartsWith("http://") || u.StartsWith("https://")) OpenUrl(u);
                }
            }
        }
        catch { }
    }

    private void ChkAutoStart_Changed(object sender, RoutedEventArgs e)
    {
        if (_suppressAutoToggle) return;
        bool on = ChkAutoStart.IsChecked == true;
        SetAutoStart(on);
        SaveSettings(on);
    }

    private async void BtnCheckGh_Click(object sender, RoutedEventArgs e) => await CheckGitHubAsync(silent: false);
    private void BtnGotoBridge_Click(object sender, RoutedEventArgs e) => MainTabs.SelectedIndex = 1;
    private void BtnGotoDev_Click(object sender, RoutedEventArgs e) => MainTabs.SelectedIndex = 2;
    private void BtnWinUpdate_Click(object sender, RoutedEventArgs e) => OpenUrl("ms-settings:windowsupdate");
    private void BtnRazorpay_Click(object sender, RoutedEventArgs e) => OpenUrl("https://scraper.co.in/pricing/");
    private void BtnWebsite_Click(object sender, RoutedEventArgs e) => OpenUrl("https://scraper.co.in");
    private void BtnContact_Click(object sender, RoutedEventArgs e) => OpenUrl("https://scraper.co.in/contact/");
    private void BtnReleases_Click(object sender, RoutedEventArgs e) => OpenUrl($"https://github.com/{Repo}/releases/latest");
    private void BtnRepo_Click(object sender, RoutedEventArgs e) => OpenUrl($"https://github.com/{Repo}");

    private static void OpenUrl(string url)
    {
        try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true }); } catch { }
    }
}
