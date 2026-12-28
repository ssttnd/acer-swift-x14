// "Windows Defender" in the look of Windows 7, over the Defender service of Windows 10 (WMI provider and MpCmdRun.exe).
// Pictures come from the Windows 7 MsMpRes.dll; enlarged copies from hidpi-art\MsMpRes.dll\<id>.png are used above 100%.
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Management;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Effects;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Microsoft.Win32;

static class Native
{
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr LoadLibraryExW(string f, IntPtr h, uint x);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindResourceW(IntPtr m, IntPtr n, string t);
    [DllImport("kernel32.dll")] static extern uint SizeofResource(IntPtr m, IntPtr r);
    [DllImport("kernel32.dll")] static extern IntPtr LoadResource(IntPtr m, IntPtr r);
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern uint SHDefExtractIconW(string file, int index, uint flags, out IntPtr large, IntPtr small, uint size);
    [DllImport("user32.dll")] static extern bool DestroyIcon(IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);

    public static readonly string Dll = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), @"Defender-7\MsMpRes.dll");
    static readonly string Art = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), @"Windhawk\hidpi-art\MsMpRes.dll\");
    static readonly IntPtr mod = LoadLibraryExW(Dll, IntPtr.Zero, 0x22);
    public static readonly double Scale = GetScale();
    static readonly Dictionary<int, ImageSource> cache = new Dictionary<int, ImageSource>();
    static double GetScale() { using (var g = System.Drawing.Graphics.FromHwnd(IntPtr.Zero)) return g.DpiX / 96.0; }

    public static ImageSource Png(int id)
    {
        ImageSource s; if (cache.TryGetValue(id, out s)) return s;
        byte[] b = null; string big = Art + id + ".png";
        if (Scale > 1 && File.Exists(big)) b = File.ReadAllBytes(big);
        else { var r = FindResourceW(mod, (IntPtr)id, "PNG"); if (r != IntPtr.Zero) { b = new byte[SizeofResource(mod, r)]; Marshal.Copy(LoadResource(mod, r), b, 0, b.Length); } }
        if (b != null) { var i = new BitmapImage(); i.BeginInit(); i.CacheOption = BitmapCacheOption.OnLoad; i.StreamSource = new MemoryStream(b); i.EndInit(); i.Freeze(); s = i; }
        return cache[id] = s;
    }
    public static ImageSource Icon(string file, int index, int dip)
    {
        IntPtr h; if (SHDefExtractIconW(file, index, 0, out h, IntPtr.Zero, (uint)Math.Round(dip * Scale)) != 0 || h == IntPtr.Zero) return null;
        try { var b = Imaging.CreateBitmapSourceFromHIcon(h, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); b.Freeze(); return b; } finally { DestroyIcon(h); }
    }
}

// The WMI provider that the Defender cmdlets of PowerShell use.
static class Mp
{
    const string Ns = @"root\Microsoft\Windows\Defender";
    public static List<Dictionary<string, object>> Get(string cls)
    {
        using (var q = new ManagementObjectSearcher(Ns, "SELECT * FROM " + cls)) using (var c = q.Get())
            return c.Cast<ManagementObject>().Select(o => { using (o) return o.Properties.Cast<PropertyData>().ToDictionary(p => p.Name, p => p.Value); }).ToList();
    }
    public static void Call(string cls, string method, Dictionary<string, object> args)
    {
        using (var c = new ManagementClass(Ns, cls, null)) using (var p = c.GetMethodParameters(method))
        {
            foreach (var a in args) p[a.Key] = a.Value;
            using (var r = c.InvokeMethod(method, p, null)) { uint e = r == null ? 0 : Convert.ToUInt32(r["ReturnValue"]); if (e != 0) throw new Win32Exception(unchecked((int)e)); }
        }
    }
    public static string CmdRun
    {
        get
        {
            using (var k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Windows Defender"))
            {
                var d = k == null ? null : k.GetValue("InstallLocation") as string; if (d != null && File.Exists(Path.Combine(d, "MpCmdRun.exe"))) return Path.Combine(d, "MpCmdRun.exe");
            }
            return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), @"Windows Defender\MpCmdRun.exe");
        }
    }
    public static Process Start(string args) { return Process.Start(new ProcessStartInfo(CmdRun, args) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true }); }
    public static int Run(string args, out string text) { using (var p = Start(args)) { text = p.StandardOutput.ReadToEnd(); p.WaitForExit(); return p.ExitCode; } }
    // "20261228051505.000000+000" as local time; empty before the first scan
    public static DateTime? Time(object v) { try { var s = v as string; if (s == null || s.StartsWith("1601")) return null; return ManagementDateTimeConverter.ToDateTime(s); } catch (ArgumentException) { return null; } }
    public static bool Bool(Dictionary<string, object> d, string n) { object v; return d.TryGetValue(n, out v) && v is bool && (bool)v; }
    public static int Int(Dictionary<string, object> d, string n) { object v; return d.TryGetValue(n, out v) && v != null ? Convert.ToInt32(v) : 0; }
    public static string[] List(Dictionary<string, object> d, string n) { object v; return d.TryGetValue(n, out v) && v is string[] ? (string[])v : new string[0]; }
}

public class Row { public string Name { get; set; } public string Level { get; set; } public string Action { get; set; } public string Date { get; set; } public string Status { get; set; } public string Detail; public long Id; public DateTime When; }

class App
{
    static readonly string[] Days = { "Daily", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    readonly Window w = Load("Main.xaml");
    readonly bool admin = new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator);
    readonly List<string> trail = new List<string>(); int at = -1; string page = "";
    readonly DispatcherTimer tick = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) }; int beat;
    Dictionary<string, object> status, pref; string statusError; bool refreshing; int found;
    Process scan; string scanName; DateTime scanStart, scanEnd; bool scanStopped; string scanResult; TextBlock elapsed;
    bool updating; string updateError;

    static Window Load(string res) { using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(res)) return (Window)XamlReader.Load(s); }
    T F<T>(string n) where T : class { return (T)w.FindName(n); }
    static Brush C(string s) { return (Brush)new BrushConverter().ConvertFromString(s); }

    // ---- small building blocks
    static Image Pic(int id, double size) { var i = new Image { Source = Native.Png(id), Width = size, Height = size, Stretch = Stretch.Uniform }; RenderOptions.SetBitmapScalingMode(i, BitmapScalingMode.HighQuality); return i; }
    static TextBlock T(string s, double l = 0, double t = 0, double r = 0, double b = 0) { return new TextBlock { Text = s, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(l, t, r, b) }; }
    static TextBlock Title(string s) { return new TextBlock { Text = s, FontSize = 18, Margin = new Thickness(8, 6, 0, 8) }; }
    static Hyperlink L(string s, Action a) { var h = new Hyperlink(new Run(s)) { Foreground = C("#0066CC") }; h.Click += (x, e) => a(); return h; }
    static UIElement Section(string s) { var d = new DockPanel { Margin = new Thickness(8, 4, 6, 8) }; d.Children.Add(new TextBlock { Text = s, Foreground = C("#707070") }); d.Children.Add(new Border { Height = 1, Background = C("#D5DFE5"), Margin = new Thickness(4, 2, 0, 0) }); return d; }
    Button Btn(string text, Action a, bool shield = false)
    {
        var p = new StackPanel { Orientation = Orientation.Horizontal };
        if (shield && !admin) p.Children.Add(new Image { Source = Native.Icon(Path.Combine(Environment.SystemDirectory, "imageres.dll"), -78, 16), Width = 16, Height = 16, Margin = new Thickness(0, 0, 5, 0) });
        p.Children.Add(new AccessText { Text = text, VerticalAlignment = VerticalAlignment.Center });
        var b = new Button { Content = p, Padding = new Thickness(10, 2, 10, 2), MinWidth = 80, MinHeight = 24, Margin = new Thickness(8, 0, 0, 0) };
        System.Windows.Automation.AutomationProperties.SetName(b, text.Replace("_", "")); b.Click += (s, e) => a(); return b;
    }
    static UIElement Footer(params UIElement[] b) { var p = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 7, 6, 7) }; foreach (var x in b) p.Children.Add(x); var o = new Border { Background = C("#DCDCDC"), Child = p }; DockPanel.SetDock(o, Dock.Bottom); return o; }
    static T Put<T>(Panel p, T e, Dock d) where T : UIElement { DockPanel.SetDock(e, d); p.Children.Add(e); return e; }
    void Error(string s) { MessageBox.Show(w, s, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); }
    static void Open(string url) { try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true }); } catch (Win32Exception) { } }
    bool Elevate(string args)
    {
        // the new window continues this one: same place, same size, same Back and Forward history
        var r = w.RestoreBounds; if (!r.IsEmpty) args += string.Format(System.Globalization.CultureInfo.InvariantCulture, " /trail:{0}:{1} /place:{2:0},{3:0},{4:0},{5:0},{6}", string.Join(",", trail), at, r.X, r.Y, r.Width, r.Height, w.WindowState == WindowState.Maximized ? 1 : 0);
        try { Process.Start(new ProcessStartInfo(Assembly.GetExecutingAssembly().Location, args) { UseShellExecute = true, Verb = "runas" }); w.Close(); return true; } catch (Win32Exception) { return false; } }

    App(string[] a)
    {
        w.Icon = Native.Icon(Native.Dll, -103, 32); F<Image>("Plate").Source = Native.Png(281);
        foreach (var n in new[] { "Plate" }) RenderOptions.SetBitmapScalingMode(F<Image>(n), BitmapScalingMode.HighQuality);
        Bar("Home", "Home", 289, 290, 291, () => Go("home")); Bar("Scan", "Scan", 286, 287, 288, () => StartScan(1, null)); Bar("History", "History", 292, 293, 294, () => Go("history"));
        Bar("Tools", "Tools", 295, 296, 297, () => Go("tools")); Bar("Help", null, 298, 299, 298, () => Open("https://support.microsoft.com/windows"));
        Arrow("ScanMenu", new[] { Tuple.Create("_Quick scan", (Action)(() => StartScan(1, null))), Tuple.Create("_Full scan", (Action)(() => StartScan(2, null))), Tuple.Create("_Custom scan...", (Action)(() => Go("custom"))) });
        Arrow("HelpMenu", new[] { Tuple.Create("Windows Defender _Help", (Action)(() => Open("https://support.microsoft.com/windows"))), Tuple.Create("Check for _updates", (Action)Update), Tuple.Create("_About Windows Defender", (Action)About) });
        F<Button>("Back").Click += (s, e) => { if (at > 0) { at--; Show(trail[at]); } }; F<Button>("Forward").Click += (s, e) => { if (at < trail.Count - 1) { at++; Show(trail[at]); } };
        w.Closing += (s, e) =>
        {
            if (scan == null) return;
            if (MessageBox.Show(w, "A scan is in progress, are you sure you want to exit?\nIf you exit, the scan will be cancelled.", w.Title, MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes) e.Cancel = true; else StopScan();
        };
        tick.Tick += (s, e) => { if (elapsed != null && scan != null) elapsed.Text = Span(DateTime.Now - scanStart); if (++beat % 10 == 0) Refresh(); }; tick.Start();
        string p = (a.FirstOrDefault() ?? "").TrimStart('/', '-').ToLowerInvariant(); if (p == "scan") StartScan(a.Length > 1 && a[1] == "2" ? 2 : 1, null);
        var pages = new[] { "home", "history", "tools", "options", "spynet", "quarantine", "allowed", "custom" };
        foreach (var x in a)
        {
            var m = Regex.Match(x, "^/trail:([a-z,]+):([0-9]{1,4})$"); int n;
            if (m.Success) { var t = m.Groups[1].Value.Split(','); n = int.Parse(m.Groups[2].Value); if (n < t.Length && t.All(pages.Contains)) { trail.Clear(); trail.AddRange(t); at = n; } }
            m = Regex.Match(x, "^/place:(-?[0-9]{1,6}),(-?[0-9]{1,6}),([0-9]{1,6}),([0-9]{1,6}),([01])$");
            if (m.Success) { w.WindowStartupLocation = WindowStartupLocation.Manual; w.Left = int.Parse(m.Groups[1].Value); w.Top = int.Parse(m.Groups[2].Value); w.Width = int.Parse(m.Groups[3].Value); w.Height = int.Parse(m.Groups[4].Value); if (m.Groups[5].Value == "1") w.WindowState = WindowState.Maximized; }
        }
        Go(pages.Contains(p) ? p : "home"); Refresh();
    }
    void Bar(string n, string text, int normal, int hot, int off, Action a)
    {
        var b = F<Button>(n); var i = Pic(normal, 30); var p = new StackPanel { Orientation = Orientation.Horizontal }; p.Children.Add(i); if (text != null) p.Children.Add(new TextBlock { Text = text, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 1) });
        b.Content = p; b.Click += (s, e) => a(); b.MouseEnter += (s, e) => i.Source = Native.Png(hot); b.MouseLeave += (s, e) => i.Source = Native.Png(b.IsEnabled ? normal : off); b.IsEnabledChanged += (s, e) => { i.Source = Native.Png(b.IsEnabled ? normal : off); b.Opacity = b.IsEnabled ? 1 : .6; };
    }
    void Arrow(string n, Tuple<string, Action>[] items)
    {
        var b = F<Button>(n); b.Content = new Image { Source = Native.Png(300), Width = 18, Height = 30 }; var m = new ContextMenu { PlacementTarget = b, Placement = System.Windows.Controls.Primitives.PlacementMode.Bottom };
        foreach (var x in items) { var it = new MenuItem { Header = x.Item1 }; var act = x.Item2; it.Click += (s, e) => act(); m.Items.Add(it); }
        b.Click += (s, e) => m.IsOpen = true; b.ContextMenu = m;
    }

    // ---- navigation
    void Go(string p) { if (at >= 0 && trail[at] == p) { Show(p); return; } trail.RemoveRange(at + 1, trail.Count - at - 1); trail.Add(p); at++; Show(p); }
    void Show(string p)
    {
        if (!admin && (p == "options" || p == "quarantine" || p == "allowed" || p == "spynet")) { if (!Elevate("/" + p)) { trail.RemoveAt(at); at--; Nav(); } return; }
        page = p; elapsed = null; Nav();
        try { F<ContentControl>("Page").Content = p == "history" ? History() : p == "tools" ? Tools() : p == "options" ? Options() : p == "spynet" ? SpyNet() : p == "quarantine" ? Quarantine() : p == "allowed" ? Allowed() : p == "custom" ? Custom() : Home(); }
        catch (ManagementException e) { F<ContentControl>("Page").Content = T(e.Message, 12, 12, 12); }
    }
    void Nav()
    {
        var b = F<Button>("Back"); var f = F<Button>("Forward"); b.IsEnabled = at > 0; f.IsEnabled = at < trail.Count - 1;
        ((Image)b.Content).Source = Native.Png(at > 0 ? 268 : 269); ((Image)f.Content).Source = Native.Png(f.IsEnabled ? 277 : 278); F<Button>("Scan").IsEnabled = F<Button>("ScanMenu").IsEnabled = scan == null;
    }
    async void Refresh()
    {
        if (refreshing) return; refreshing = true; string err = null; Dictionary<string, object> s = null, p = null; int n = 0;
        await Task.Run(() => { try { s = Mp.Get("MSFT_MpComputerStatus").FirstOrDefault(); p = Mp.Get("MSFT_MpPreference").FirstOrDefault(); try { n = Mp.Get("MSFT_MpThreat").Count(x => Mp.Bool(x, "IsActive")); } catch (ManagementException) { } } catch (Exception e) { err = e.Message; } });
        refreshing = false; status = s; pref = p; statusError = err; found = n; if (page == "home") Show("home");
    }

    // ---- home
    static UIElement Box(int kind, string title, UIElement body) // 0 green, 1 yellow, 2 red, 3 blue
    {
        string[] from = { "#4C9A2A", "#F4B408", "#B8160C", "#3A6EA5" }, to = { "#9CCB6E", "#FECD45", "#E2685E", "#8FB4DB" }; int[] pic = { 140, 146, 137, 315 };
        var g = new Grid { Margin = new Thickness(10, 6, 12, 8) }; var o = new Border { BorderBrush = C(from[kind]), BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(3), Margin = new Thickness(6, 4, 0, 0) };
        var d = new DockPanel(); Put(d, new Border { Background = new LinearGradientBrush(((SolidColorBrush)C(from[kind])).Color, ((SolidColorBrush)C(to[kind])).Color, 0), Height = 22, Child = new TextBlock { Text = title, Foreground = Brushes.White, FontWeight = FontWeights.Bold, Margin = new Thickness(26, 0, 8, 0), VerticalAlignment = VerticalAlignment.Center } }, Dock.Top);
        d.Children.Add(body); o.Child = d; g.Children.Add(o); var i = Pic(pic[kind], 28); i.HorizontalAlignment = HorizontalAlignment.Left; i.VerticalAlignment = VerticalAlignment.Top; g.Children.Add(i); return g;
    }
    static DockPanel Body(string text, params Button[] b) { var d = new DockPanel { Margin = new Thickness(12, 10, 8, 10) }; foreach (var x in b) { x.VerticalAlignment = VerticalAlignment.Top; Put(d, x, Dock.Right); } d.Children.Add(T(text)); return d; }
    static UIElement Table(params object[] v)
    {
        var g = new Grid { Margin = new Thickness(12, 5, 8, 5) }; g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(155) }); g.ColumnDefinitions.Add(new ColumnDefinition());
        for (int i = 0; i < v.Length; i += 2)
        {
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); var x = T((string)v[i], 0, 1, 0, 1); var y = v[i + 1] as TextBlock ?? T(v[i + 1] as string); y.Margin = new Thickness(0, 1, 0, 1);
            Grid.SetRow(x, i / 2); Grid.SetRow(y, i / 2); Grid.SetColumn(y, 1); g.Children.Add(x); g.Children.Add(y);
        }
        return g;
    }
    static string Span(TimeSpan t) { return string.Format("{0:00}:{1:00}:{2:00}", (int)t.TotalHours, t.Minutes, t.Seconds); }
    static string When(DateTime d) { return (d.Date == DateTime.Today ? "Today" : d.ToString("d")) + " at " + d.ToString("t"); }
    UIElement Home()
    {
        var root = new DockPanel(); var bottom = Put(root, new StackPanel { Margin = new Thickness(7, 0, 12, 8) }, Dock.Bottom); bottom.Children.Add(new TextBlock { Text = "Status", FontWeight = FontWeights.Bold, Margin = new Thickness(0, 0, 0, 2) });
        var top = new StackPanel(); root.Children.Add(top); var s = status;
        bool ok = s != null, rtp = ok && Mp.Bool(s, "RealTimeProtectionEnabled"), old = ok && Mp.Bool(s, "DefenderSignaturesOutOfDate");
        if (scan != null)
        {
            elapsed = T(Span(DateTime.Now - scanStart)); var p = new StackPanel(); p.Children.Add(Body(scanName == "Full scan" ? "This might take a few hours." : "This might take a few minutes.", Btn("_Stop scan", StopScan)));
            p.Children.Add(new ProgressBar { IsIndeterminate = true, Height = 15, Margin = new Thickness(12, 0, 12, 8) }); p.Children.Add(Table("Scan type:", scanName, "Start time:", scanStart.ToString("t"), "Time elapsed:", elapsed)); top.Children.Add(Box(3, "Scanning your computer...", p));
        }
        else if (statusError != null) top.Children.Add(Box(1, "Service has stopped", Body("A problem caused this program's service to stop. Restart your computer to start the service.\n" + statusError)));
        else if (ok && !Mp.Bool(s, "AntivirusEnabled")) top.Children.Add(Box(1, "This program is turned off", Body("If you are using another program that checks for harmful or unwanted software, use the Action Center to check that program's status.")));
        else if (found > 0) top.Children.Add(Box(2, "Review harmful or potentially unwanted items: " + found + " total", Body("Programs that might compromise your privacy or damage your computer were detected.", Btn("Cl_ean system", Clean, true))));
        else if (ok && !rtp) top.Children.Add(Box(1, "Real-time protection is turned off", Body("Turn on real-time protection to be alerted when harmful or unwanted software attempts to run or install itself on this computer.", Btn("_Turn on now", () => { if (admin) Save(new Dictionary<string, object> { { "DisableRealtimeMonitoring", false } }); else Elevate("/options"); }, true))));
        else if (ok && old && !updating) top.Children.Add(Box(1, "Check for new definitions", Body("Updated definitions enable detections of the latest harmful or unwanted software and prevent it from running on your computer.", Btn("Chec_k for updates now", Update))));
        else if (ok) top.Children.Add(Box(0, "No unwanted or harmful software detected.", Body("Your computer is running normally.")));
        else top.Children.Add(T("Loading...", 16, 14));
        if (updating) { var p = new StackPanel(); p.Children.Add(T("Searching for definition updates and installing them. This might take a few minutes.", 12, 10, 8, 8)); p.Children.Add(new ProgressBar { IsIndeterminate = true, Height = 15, Margin = new Thickness(12, 0, 12, 12) }); top.Children.Add(Box(3, "Checking for updates", p)); }
        else if (updateError != null) top.Children.Add(updateError == "" ? Box(0, "Check for updates", Body("Your program is up-to-date.")) : Box(1, "The program can't check for definition updates.", Body(updateError)));
        if (scan == null && scanResult != null)
        {
            top.Children.Add(Section("Scan statistics")); top.Children.Add(new Border { Margin = new Thickness(6, 0, 0, 0), Child = Table("Scan type:", scanName, "Start time:", scanStart.ToString("t"), "Time elapsed:", Span(scanEnd - scanStart), "Result:", scanResult) });
        }
        if (s != null)
        {
            var q = Mp.Time(s["QuickScanEndTime"]); var f = Mp.Time(s["FullScanEndTime"]); bool full = f != null && (q == null || f > q); var last = full ? f : q; var def = Mp.Time(s["AntivirusSignatureLastUpdated"]); string sch = "Not available";
            if (pref != null) { int d = Mp.Int(pref, "ScanScheduleDay"); sch = d == 8 ? "Do not auto scan" : Days[Math.Min(d, 7)] + " around " + DateTime.Today.Add(Clock(pref["ScanScheduleTime"])).ToString("t") + " (" + (Mp.Int(pref, "ScanParameters") == 2 ? "Full scan" : "Quick scan") + ")"; }
            bottom.Children.Add(new Border { BorderBrush = C("#8E9BA8"), BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(2), Child = Table("Last scan:", last == null ? "Not available" : When(last.Value) + " (" + (full ? "Full scan" : "Quick scan") + ")", "Scan schedule:", sch, "Real-time protection:", rtp ? "On" : "Off", "Antivirus definitions:", "Version " + s["AntivirusSignatureVersion"] + (def == null ? "" : " created on " + def.Value.ToString("d") + " at " + def.Value.ToString("t"))) });
        }
        return root;
    }
    static TimeSpan Clock(object v) { var s = v as string ?? ""; int h, m; return s.Length > 12 && int.TryParse(s.Substring(8, 2), out h) && int.TryParse(s.Substring(10, 2), out m) && h < 24 && m < 60 ? new TimeSpan(h, m, 0) : new TimeSpan(2, 0, 0); }

    // ---- actions
    async void StartScan(int type, string[] paths)
    {
        if (scan != null) return; scanName = type == 1 ? "Quick scan" : type == 2 ? "Full scan" : "Custom scan"; scanStart = DateTime.Now; scanStopped = false; scanResult = null; updateError = null; int worst = 0; string text = "";
        try
        {
            foreach (var x in paths ?? new string[] { null })
            {
                var p = scan = Mp.Start("-Scan -ScanType " + type + (x == null ? "" : " -File \"" + (x.EndsWith("\\") ? x + "\\" : x) + "\"")); Go("home"); Nav();
                string t = await Task.Run(() => { var o = p.StandardOutput.ReadToEnd(); p.WaitForExit(); return o; }); if (p.ExitCode != 0) { worst = p.ExitCode; text = t; } p.Dispose(); if (scanStopped) break;
            }
        }
        catch (Win32Exception e) { worst = 1; text = e.Message; }
        scan = null; scanEnd = DateTime.Now; string code = Regex.Match(text, "0x[0-9A-Fa-f]{8}").Value;
        scanResult = scanStopped ? "The scan was cancelled." : worst == 0 ? "No unwanted or harmful software detected." : code == "" && Regex.IsMatch(text, "threat", RegexOptions.IgnoreCase) ? "Harmful or unwanted items were detected. See History." : "Error encountered" + (code == "" ? "" : ": " + code);
        Nav(); if (page == "home") Show("home"); Refresh();
    }
    async void StopScan() { if (scan == null || scanStopped) return; scanStopped = true; var p = scan; int code = 0; string t; await Task.Run(() => { try { code = Mp.Run("-Scan -Cancel", out t); if (type3(p)) p.Kill(); } catch (InvalidOperationException) { } catch (Win32Exception) { } }); }
    bool type3(Process p) { return scanName == "Custom scan" && !p.HasExited; }
    async void Update()
    {
        if (updating) return; updating = true; updateError = null; Go("home"); string t = ""; int code = -1;
        await Task.Run(() => { try { code = Mp.Run("-SignatureUpdate", out t); if (code != 0) code = Mp.Run("-SignatureUpdate -MMPC", out t); } catch (Win32Exception e) { t = e.Message; } });
        var h = Regex.Match(t, "0x[0-9A-Fa-f]{8}").Value; updating = false; updateError = code == 0 ? "" : h != "" ? "Error found: " + h + "." : "Make sure that you have an active connection to the Internet and try again."; Refresh(); if (page == "home") Show("home");
    }
    async void Clean() { if (!admin) { Elevate("/home"); return; } string err = null; await Task.Run(() => { try { Mp.Call("MSFT_MpThreat", "Remove", new Dictionary<string, object>()); } catch (Exception e) { err = e.Message; } }); if (err != null) Error(err); Refresh(); }
    bool Save(Dictionary<string, object> v, string method = "Set")
    {
        try { w.Cursor = System.Windows.Input.Cursors.Wait; Mp.Call("MSFT_MpPreference", method, v); pref = Mp.Get("MSFT_MpPreference").FirstOrDefault(); Refresh(); return true; } catch (Exception e) { Error("The settings couldn't be changed.\n\n" + e.Message); return false; } finally { w.Cursor = null; }
    }
    void About() { string v = status == null ? "" : "\n\nClient Version:  " + status["AMProductVersion"] + "\nEngine Version: " + status["AMEngineVersion"] + "\nAntivirus definitions: " + status["AntivirusSignatureVersion"]; MessageBox.Show(w, "Windows Defender" + v, "About Windows Defender", MessageBoxButton.OK, MessageBoxImage.Information); }

    // ---- tools and settings
    UIElement Tools()
    {
        var p = new StackPanel(); p.Children.Add(Title("Tools and Settings"));
        Func<int, string, string, Action, UIElement> item = (id, name, text, a) => { var d = new DockPanel { Margin = new Thickness(26, 2, 14, 10) }; var i = Pic(id, 24); i.VerticalAlignment = VerticalAlignment.Top; Put(d, i, Dock.Left); var t = new TextBlock { Margin = new Thickness(6, 0, 0, 0), TextWrapping = TextWrapping.Wrap }; t.Inlines.Add(L(name, a)); t.Inlines.Add(new LineBreak()); t.Inlines.Add(new Run(text) { Foreground = C("#606060") }); d.Children.Add(t); return d; };
        Action<UIElement[]> grid = x => { var g = new System.Windows.Controls.Primitives.UniformGrid { Columns = 2 }; foreach (var e in x) g.Children.Add(e); p.Children.Add(g); };
        p.Children.Add(Section("Settings")); grid(new[] { item(248, "Options", "Choose how you want the program to run.", () => Go("options")), item(249, "Microsoft SpyNet", "Join the online community that helps identify and stop spyware infections.", () => Go("spynet")) });
        p.Children.Add(Section("Tools")); grid(new[] { item(347, "Quarantined items", "Remove or restore software that was prevented from running.", () => Go("quarantine")), item(343, "Allowed items", "View software that you have chosen not to monitor.", () => Go("allowed")),
            item(253, "Windows Defender website", "Get more tools and the latest security information online.", () => Open("https://www.microsoft.com/wdsi")), item(253, "Microsoft Malware Protection Center", "Get information on definition updates and up to date information on malware.", () => Open("https://www.microsoft.com/wdsi/defenderupdates")) });
        return p;
    }
    UIElement Options()
    {
        pref = Mp.Get("MSFT_MpPreference").First(); var v = new Dictionary<string, object>(); var root = new DockPanel(); Put(root, Title("Options"), Dock.Top);
        var body = new ContentControl { Margin = new Thickness(12, 0, 10, 0), Focusable = false }; var list = new ListBox { Width = 170, Margin = new Thickness(8, 0, 0, 8) };
        root.Children.Add(Footer(Btn("_Save", () => { if (v.Count == 0 || Save(v)) { v.Clear(); Go("tools"); } }), Btn("_Cancel", () => Go("tools")))); Put(root, list, Dock.Left);
        bool managed = Policy("Exclusions").Any(); if (managed) { var n = T("Some settings are managed by your system administrator.", 0, 0, 10, 8); n.Foreground = C("#606060"); n.HorizontalAlignment = HorizontalAlignment.Right; Put(root, n, Dock.Bottom); }
        root.Children.Add(new ScrollViewer { Content = body, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false });
        Func<string, bool> val = k => v.ContainsKey(k) ? (bool)v[k] : Mp.Bool(pref, k); Func<string, int> num = k => v.ContainsKey(k) ? Convert.ToInt32(v[k]) : Mp.Int(pref, k);
        Func<string, string, bool, string, UIElement> check = (k, text, inv, hint) => { var s = new StackPanel { Margin = new Thickness(0, 0, 0, 10) }; var c = new CheckBox { Content = new AccessText { Text = text, TextWrapping = TextWrapping.Wrap }, IsChecked = val(k) != inv }; c.Click += (x, e) => v[k] = (c.IsChecked == true) != inv; s.Children.Add(c); if (hint != null) { var t = T(hint, 18, 2); t.Foreground = C("#606060"); s.Children.Add(t); } return s; };
        Func<string, string[], int, Action<int>, UIElement> combo = (text, items, sel, set) => { var d = new DockPanel { Margin = new Thickness(18, 0, 0, 8), HorizontalAlignment = HorizontalAlignment.Left }; Put(d, new Label { Content = text, Width = 130, Padding = new Thickness(0, 3, 0, 0) }, Dock.Left); var c = new ComboBox { Width = 220, ItemsSource = items, SelectedIndex = sel }; System.Windows.Automation.AutomationProperties.SetName(c, text.Replace("_", "")); c.SelectionChanged += (x, e) => set(c.SelectedIndex); d.Children.Add(c); return d; };
        var pages = new Dictionary<string, Func<UIElement>>();
        pages["Automatic scanning"] = () =>
        {
            var p = new StackPanel(); int day = num("ScanScheduleDay"); var on = new CheckBox { Content = new AccessText { Text = "A_utomatically scan my computer (recommended)" }, IsChecked = day != 8, Margin = new Thickness(0, 0, 0, 10) }; p.Children.Add(on);
            var f = new StackPanel { IsEnabled = day != 8 }; p.Children.Add(f); object tv; var clock = v.TryGetValue("ScanScheduleTime", out tv) ? Clock(tv) : Clock(pref["ScanScheduleTime"]);
            f.Children.Add(combo("Fre_quency:", Days, day == 8 ? 0 : day, i => v["ScanScheduleDay"] = (byte)i)); on.Click += (x, e) => { f.IsEnabled = on.IsChecked == true; v["ScanScheduleDay"] = (byte)(on.IsChecked == true ? 0 : 8); };
            f.Children.Add(combo("Approximate _time:", Enumerable.Range(0, 24).Select(h => DateTime.Today.AddHours(h).ToString("t")).ToArray(), clock.Hours, i => v["ScanScheduleTime"] = ManagementDateTimeConverter.ToDmtfDateTime(DateTime.Today.AddHours(i))));
            f.Children.Add(combo("Ty_pe:", new[] { "Quick scan", "Full scan" }, num("ScanParameters") == 2 ? 1 : 0, i => v["ScanParameters"] = (byte)(i + 1)));
            p.Children.Add(check("CheckForSignaturesBeforeRunningScan", "Chec_k for updated definitions before scanning", false, null)); p.Children.Add(check("ScanOnlyIfIdleEnabled", "_Run a scan only when system is idle", false, null)); return p;
        };
        pages["Default actions"] = () =>
        {
            var p = new StackPanel(); p.Children.Add(T("Choose the action that you want to display or apply when items with these alert levels are detected.", 0, 0, 0, 10)); var ids = new[] { 0, 2, 3, 6 }; var names = new[] { "Recommended action based on definitions", "Quarantine", "Remove", "Allow" };
            foreach (var x in new[] { "Severe|Se_vere alert items:", "High|_High alert items:", "Moderate|_Medium alert items:", "Low|_Low alert items:" }) { var k = x.Split('|')[0] + "ThreatDefaultAction"; bool worst = k[0] == 'S' || k[0] == 'H'; int cur = Math.Max(0, Array.IndexOf(ids, num(k))); p.Children.Add(combo(x.Split('|')[1], worst && cur != 3 ? names.Take(3).ToArray() : names, cur, i => v[k] = (byte)ids[i])); } return p;
        };
        pages["Real-time protection"] = () => { var p = new StackPanel(); p.Children.Add(check("DisableRealtimeMonitoring", "Use real-time protectio_n (recommended)", true, "When the setting is on, this program will alert all users if spyware or other potentially unwanted software attempts to run or install itself on this computer.")); p.Children.Add(check("DisableIOAVProtection", "Scan do_wnloaded files and attachments", true, null)); p.Children.Add(check("DisableBehaviorMonitoring", "Scan _programs that run on my computer", true, null)); return p; };
        pages["Excluded files and folders"] = () => Exclude("ExclusionPath", "Paths", "_Do not scan these files or locations:"); pages["Excluded file types"] = () => Exclude("ExclusionExtension", "Extensions", "_Do not scan these file extensions (example *.jpg):"); pages["Process exclusions"] = () => Exclude("ExclusionProcess", "Processes", "_Do not scan files accessed by these processes:");
        pages["Advanced"] = () => { var p = new StackPanel(); p.Children.Add(check("DisableArchiveScanning", "Scan _archive files", true, "Scan for malicious or unwanted software in archive files such as .ZIP or .CAB.")); p.Children.Add(check("DisableEmailScanning", "Scan _e-mail", true, "Scan for malicious or unwanted software in the contents or attachments of e-mail.")); p.Children.Add(check("DisableRemovableDriveScanning", "Scan re_movable drives", true, "Scan for malicious or unwanted software in the contents of removable drives such as USB flash drives.")); p.Children.Add(check("DisableRestorePoint", "Create _restore point", true, "Create a restore point before applying actions to detected items.")); return p; };
        foreach (var k in pages.Keys) list.Items.Add(new ListBoxItem { Content = k, Padding = new Thickness(6, 4, 6, 4) }); list.SelectionChanged += (s, e) => body.Content = pages[(string)((ListBoxItem)list.SelectedItem).Content](); list.SelectedIndex = 0; return root;
    }
    static IEnumerable<string> Policy(string sub) { using (var k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Policies\Microsoft\Windows Defender\" + sub)) return k == null ? new string[0] : k.GetValueNames(); }
    UIElement Exclude(string prop, string sub, string label)
    {
        var p = new StackPanel(); var box = new TextBox { MinWidth = 230 }; p.Children.Add(new Label { Content = label, Target = box, Padding = new Thickness(0, 0, 0, 4) }); var top = new DockPanel(); var list = new ListBox { Height = 220, Margin = new Thickness(0, 8, 0, 8) }; System.Windows.Automation.AutomationProperties.SetName(list, label.Replace("_", ""));
        var fixedOnes = new HashSet<string>(Policy(@"Exclusions\" + sub), StringComparer.OrdinalIgnoreCase); Action fill = () => list.ItemsSource = Mp.List(pref, prop).OrderBy(x => x).ToArray();
        Put(top, Btn("_Add", () => { var s = box.Text.Trim(); if (s == "") return; if (prop == "ExclusionExtension") { s = s.TrimStart('*', '.'); if (s.IndexOfAny("\\/:\"<>|".ToCharArray()) >= 0) { Error("A file extension cannot contain any of \\/:\"<>| characters."); return; } } if (Save(new Dictionary<string, object> { { prop, new[] { s } } }, "Add")) { box.Clear(); fill(); } }), Dock.Right);
        if (prop != "ExclusionExtension") Put(top, Btn("_Browse...", () => { if (prop == "ExclusionProcess") { var d = new OpenFileDialog { Filter = "Programs|*.exe|All files|*.*" }; if (d.ShowDialog(w) == true) box.Text = d.FileName; } else { var f = Folder(); if (f != null) box.Text = f; } }), Dock.Right);
        top.Children.Add(box); p.Children.Add(top); p.Children.Add(list); var rem = Btn("_Remove", () => { var s = list.SelectedItem as string; if (s != null && Save(new Dictionary<string, object> { { prop, new[] { s } } }, "Remove")) fill(); }); rem.HorizontalAlignment = HorizontalAlignment.Right; rem.IsEnabled = false; p.Children.Add(rem);
        var note = T("(Managed by a system administrator)"); note.Foreground = C("#606060"); note.Visibility = Visibility.Hidden; p.Children.Add(note);
        list.SelectionChanged += (s, e) => { var x = list.SelectedItem as string; bool m = x != null && fixedOnes.Contains(x); rem.IsEnabled = x != null && !m; note.Visibility = m ? Visibility.Visible : Visibility.Hidden; }; fill(); return p;
    }
    string Folder() { using (var d = new System.Windows.Forms.FolderBrowserDialog { ShowNewFolderButton = false }) return d.ShowDialog(new Owner(new WindowInteropHelper(w).Handle)) == System.Windows.Forms.DialogResult.OK ? d.SelectedPath : null; }
    class Owner : System.Windows.Forms.IWin32Window { readonly IntPtr h; public Owner(IntPtr x) { h = x; } public IntPtr Handle { get { return h; } } }
    UIElement SpyNet()
    {
        pref = Mp.Get("MSFT_MpPreference").First(); int cur = Mp.Int(pref, "MAPSReporting"), sel = cur; var root = new DockPanel(); Put(root, Title("Join Microsoft SpyNet"), Dock.Top); root.Children.Add(Footer(Btn("_Save", () => { if (sel == cur || Save(new Dictionary<string, object> { { "MAPSReporting", (byte)sel } })) Go("tools"); }), Btn("_Cancel", () => Go("tools"))));
        var p = new StackPanel { Margin = new Thickness(12, 0, 16, 0) }; root.Children.Add(new ScrollViewer { Content = p, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }); p.Children.Add(T("Microsoft SpyNet is the online community that helps you choose how to respond to potential threats. Today it is also called cloud-delivered protection. You can choose to send basic or additional information about detected software.", 0, 0, 0, 14));
        string[] t = { "_I don't want to join Microsoft SpyNet at this time", "Join with a _basic membership", "Join with an _advanced membership" }, h = { "No information will be sent to Microsoft.", "Send basic information to Microsoft about software it detects, including where the software came from, and actions that you apply or the program applies automatically.", "In addition to basic information, the program sends more information to Microsoft about potentially unwanted software, including the location of the software, file names and how the software operates." };
        foreach (int i in new[] { 1, 2, 0 }) { int k = i; var r = new RadioButton { Content = new AccessText { Text = t[i] }, IsChecked = cur == i, GroupName = "spy" }; r.Checked += (s, e) => sel = k; p.Children.Add(r); var x = T(h[i], 18, 2, 0, 12); x.Foreground = C("#606060"); p.Children.Add(x); } return root;
    }

    // ---- lists
    static ListView Grid3(params string[] cols) { var g = new GridView(); foreach (var c in cols) { var x = c.Split('|'); g.Columns.Add(new GridViewColumn { Header = x[0], Width = double.Parse(x[2]), DisplayMemberBinding = new System.Windows.Data.Binding(x[1]) }); } var left = new Style(typeof(GridViewColumnHeader), (Style)Application.Current.TryFindResource(typeof(GridViewColumnHeader))); left.Setters.Add(new Setter(Control.HorizontalContentAlignmentProperty, HorizontalAlignment.Left)); left.Setters.Add(new Setter(Control.PaddingProperty, new Thickness(6, 0, 6, 0))); g.ColumnHeaderContainerStyle = left; return new ListView { View = g, SelectionMode = SelectionMode.Single, Margin = new Thickness(8, 2, 6, 4) }; }
    static string Level(int s) { return s == 5 ? "Severe" : s == 4 ? "High" : s == 2 ? "Medium" : s == 1 ? "Low" : "Unknown"; }
    UIElement ListPage(int pic, string title, UIElement intro, ListView list, Func<List<Row>> load, params Button[] buttons)
    {
        var root = new DockPanel(); var head = Put(root, new DockPanel(), Dock.Top); var i = Pic(pic, 24); i.Margin = new Thickness(10, 8, 0, 0); Put(head, i, Dock.Left); head.Children.Add(Title(title)); Put(root, intro, Dock.Top); if (buttons.Length > 0) root.Children.Add(Footer(buttons));
        var g = new Grid(); g.RowDefinitions.Add(new RowDefinition()); g.RowDefinitions.Add(new RowDefinition()); var d = new TextBox { IsReadOnly = true, TextWrapping = TextWrapping.Wrap, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Margin = new Thickness(8, 0, 6, 6), Text = "Loading..." }; System.Windows.Automation.AutomationProperties.SetName(d, "Details"); Grid.SetRow(d, 1); g.Children.Add(list); g.Children.Add(d); root.Children.Add(g);
        list.SelectionChanged += (s, e) => { var r = list.SelectedItem as Row; d.Text = r == null ? "" : r.Detail; }; Fill(list, d, load); return root;
    }
    async void Fill(ListView l, TextBox d, Func<List<Row>> load) { await Dispatcher.Yield(); string err = null; List<Row> r = null; await Task.Run(() => { try { r = load(); } catch (Exception e) { err = e.Message; } }); d.Text = err ?? (r.Count == 0 ? "There are no items to show." : ""); l.ItemsSource = r; if (r != null && r.Count > 0) l.SelectedIndex = 0; }
    UIElement History()
    {
        var t = new TextBlock { Margin = new Thickness(44, 0, 8, 8), TextWrapping = TextWrapping.Wrap }; t.Inlines.Add("Review actions taken on potentially unwanted software.\nTo review or monitor software that you've permitted to run on your computer, go to "); t.Inlines.Add(L("Allowed items", () => Go("allowed"))); t.Inlines.Add(".\nTo remove or restore software that was prevented from running, go to "); t.Inlines.Add(L("Quarantined items", () => Go("quarantine"))); t.Inlines.Add(".");
        var list = Grid3("Name|Name|270", "Alert level|Level|80", "Action Taken|Action|110", "Date|Date|140", "Status|Status|90"); bool a = admin;
        Func<List<Row>> load = () =>
        {
            if (!a) throw new Exception("To protect user privacy, these items are hidden. Click the View button to see them."); var th = Mp.Get("MSFT_MpThreat").GroupBy(x => Convert.ToInt64(x["ThreatID"])).ToDictionary(x => x.Key, x => x.First()); string[] act = { "Unknown", "Clean", "Quarantine", "Remove", "", "", "Allow", "", "User defined", "No action", "Block" };
            return Mp.Get("MSFT_MpThreatDetection").Select(x => { long id = Convert.ToInt64(x["ThreatID"]); Dictionary<string, object> m; th.TryGetValue(id, out m); var when = Mp.Time(x["InitialDetectionTime"]) ?? DateTime.MinValue; int c = Mp.Int(x, "CleaningActionID"); var name = m == null ? "Unknown (" + id + ")" : (string)m["ThreatName"];
                return new Row { Id = id, Name = name, Level = m == null ? "Unknown" : Level(Mp.Int(m, "SeverityID")), Action = c < act.Length ? act[c] : "Unknown", When = when, Date = when == DateTime.MinValue ? "" : when.ToString("g"), Status = Mp.Bool(x, "ActionSuccess") ? "Succeeded" : "Error encountered", Detail = "Summary:\n" + name + "\n\nResources:\n" + string.Join("\n", Mp.List(x, "Resources")) + "\n\nDetected by:\n" + x["ProcessName"] }; }).OrderByDescending(x => x.When).ToList();
        };
        return ListPage(330, "History", t, list, load, admin ? new Button[0] : new[] { Btn("_View", () => Elevate("/history"), true) });
    }
    UIElement Quarantine()
    {
        var list = Grid3("Name|Name|420", "Date|Date|180"); Button b = null;
        b = Btn("R_estore", () =>
        {
            var r = list.SelectedItem as Row; if (r == null || MessageBox.Show(w, "Restoring these items can harm your privacy, security, or the performance of this computer. Are you sure you want to restore them?", w.Title, MessageBoxButton.YesNo, MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes) return;
            string t; int c = Mp.Run("-Restore -Name \"" + r.Name.Replace("\"", "") + "\"", out t); if (c != 0) Error(t.Trim()); Show("quarantine");
        }); b.IsEnabled = false; list.SelectionChanged += (s, e) => b.IsEnabled = list.SelectedItem != null;
        return ListPage(345, "Quarantined items", T("These items have been prevented from running on your computer.", 44, 0, 8, 8), list, () => { string t; Mp.Run("-Restore -ListAll", out t); return ParseQuarantine(t); }, b);
    }
    // ThreatName = X, then lines "file:C:\path quarantined at 12/28/2026 5:15:05 AM (UTC)"
    public static List<Row> ParseQuarantine(string t)
    {
        var l = new List<Row>(); foreach (var raw in t.Split('\n')) { var s = raw.Trim(); var m = Regex.Match(s, "^ThreatName = (.+)$"); if (m.Success) { l.Add(new Row { Name = m.Groups[1].Value, Detail = "Resources:" }); continue; } if (l.Count == 0 || s == "") continue; var r = l[l.Count - 1]; m = Regex.Match(s, "^(.*) quarantined at (.+)$"); if (m.Success && r.Date == null) r.Date = m.Groups[2].Value; r.Detail += "\n" + (m.Success ? m.Groups[1].Value : s); } return l;
    }
    UIElement Allowed()
    {
        var list = Grid3("Name|Name|420", "Alert level|Level|120"); Button b = null; b = Btn("_Remove from list", () => { var r = list.SelectedItem as Row; if (r != null && Save(new Dictionary<string, object> { { "ThreatIDDefaultAction_Ids", new[] { r.Id } } }, "Remove")) Show("allowed"); }); b.IsEnabled = false; list.SelectionChanged += (s, e) => b.IsEnabled = list.SelectedItem != null;
        return ListPage(341, "Allowed items", T("Remove items from this list to have them monitored again.", 44, 0, 8, 8), list, () =>
        {
            var p = Mp.Get("MSFT_MpPreference").First(); var ids = p["ThreatIDDefaultAction_Ids"] as long[] ?? new long[0]; var act = p["ThreatIDDefaultAction_Actions"] as byte[] ?? new byte[0]; var th = Mp.Get("MSFT_MpThreat").GroupBy(x => Convert.ToInt64(x["ThreatID"])).ToDictionary(x => x.Key, x => x.First());
            return ids.Where((x, i) => i < act.Length && act[i] == 6).Select(x => { Dictionary<string, object> m; th.TryGetValue(x, out m); return new Row { Id = x, Name = m == null ? "Threat " + x : (string)m["ThreatName"], Level = m == null ? "Unknown" : Level(Mp.Int(m, "SeverityID")), Detail = "Threat ID: " + x }; }).ToList();
        }, b);
    }
    UIElement Custom()
    {
        var root = new DockPanel(); var head = Put(root, new DockPanel(), Dock.Top); var i = Pic(152, 24); i.Margin = new Thickness(10, 8, 0, 0); Put(head, i, Dock.Left); head.Children.Add(Title("Scan options")); var folders = new List<string>(); var p = new StackPanel { Margin = new Thickness(44, 0, 16, 0) };
        var q = new RadioButton { Content = "_Quick scan", Margin = new Thickness(0, 8, 0, 6) }; var f = new RadioButton { Content = "_Full scan", Margin = new Thickness(0, 0, 0, 6) }; var c = new RadioButton { Content = "Scan selected _drives and folders", IsChecked = true, Margin = new Thickness(0, 0, 0, 6) }; var list = new ListBox { Height = 170, Margin = new Thickness(18, 0, 0, 8) }; System.Windows.Automation.AutomationProperties.SetName(list, "Selected drives and folders");
        var sel = Btn("S_elect...", () => { var x = Folder(); if (x != null && !folders.Contains(x)) { folders.Add(x); list.Items.Add(x); c.IsChecked = true; } }); sel.HorizontalAlignment = HorizontalAlignment.Left; sel.Margin = new Thickness(18, 0, 0, 0); p.Children.Add(T("Choose what to scan:")); foreach (var x in new UIElement[] { q, f, c, list, sel }) p.Children.Add(x);
        root.Children.Add(Footer(Btn("S_can now", () => { if (scan != null) return; if (c.IsChecked == true && folders.Count == 0) { MessageBox.Show(w, "You have not selected any drives or folders to scan.", w.Title, MessageBoxButton.OK, MessageBoxImage.Information); return; } StartScan(q.IsChecked == true ? 1 : f.IsChecked == true ? 2 : 3, c.IsChecked == true ? folders.ToArray() : null); }), Btn("_Cancel", () => Go("home")))); root.Children.Add(p); return root;
    }

    [STAThread]
    static void Main(string[] a)
    {
        if (a.Length == 0) foreach (var p in Process.GetProcessesByName(Process.GetCurrentProcess().ProcessName)) if (p.Id != Process.GetCurrentProcess().Id && p.MainWindowHandle != IntPtr.Zero) { if (Native.IsIconic(p.MainWindowHandle)) Native.ShowWindow(p.MainWindowHandle, 9); if (Native.SetForegroundWindow(p.MainWindowHandle)) return; }
        System.Threading.SynchronizationContext.SetSynchronizationContext(new DispatcherSynchronizationContext(Dispatcher.CurrentDispatcher)); // the window starts background work before Run
        var app = new Application();
        try { app.Resources.MergedDictionaries.Add(new ResourceDictionary { Source = new Uri("/PresentationFramework.Aero, Version=4.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35;component/themes/aero.normalcolor.xaml", UriKind.Relative) }); } catch { }
        app.DispatcherUnhandledException += (s, e) => { MessageBox.Show(e.Exception.Message, "Windows Defender", MessageBoxButton.OK, MessageBoxImage.Error); e.Handled = true; };
        var main = new App(a).w; main.SourceInitialized += (s, e) => CleanResize.Attach(main);
        app.Run(main);
    }
}
