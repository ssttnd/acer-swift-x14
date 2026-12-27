// "Disk Defragmenter" in the look of Windows 7, over the defrag.exe and the ScheduledDefrag task of Windows 10.
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Xml.Linq;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;

public class Disk : INotifyPropertyChanged
{
    string last = "", progress = "";
    public string Letter { get; set; }   // "C:"
    public string Name { get; set; }
    public bool Ssd { get; set; }
    public ImageSource Icon { get; set; }
    public string Last { get { return last; } set { last = value; Raise("Last"); } }
    public string Progress { get { return progress; } set { progress = value; Raise("Progress"); } }
    public event PropertyChangedEventHandler PropertyChanged;
    void Raise(string n) { if (PropertyChanged != null) PropertyChanged(this, new PropertyChangedEventArgs(n)); }
}

static class Native
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct FileInfoW { public IntPtr Icon; public int Index; public uint Attr; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string Name; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 80)] public string Type; }
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SHGetFileInfoW(string p, uint a, ref FileInfoW i, uint size, uint flags);
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern uint SHDefExtractIconW(string file, int index, uint flags, out IntPtr large, IntPtr small, uint size);
    [DllImport("user32.dll")] static extern bool DestroyIcon(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern SafeFileHandle CreateFileW(string f, uint access, uint share, IntPtr sa, uint mode, uint flags, IntPtr t);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool DeviceIoControl(SafeFileHandle h, uint code, int[] input, int inSize, byte[] output, int outSize, out int got, IntPtr o);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool GetVolumeNameForVolumeMountPointW(string root, StringBuilder name, int size);
    [DllImport("kernel32.dll")] static extern bool AttachConsole(int pid);
    [DllImport("kernel32.dll")] static extern bool FreeConsole();
    [DllImport("kernel32.dll")] static extern bool SetConsoleCtrlHandler(IntPtr h, bool add);
    [DllImport("kernel32.dll")] static extern bool GenerateConsoleCtrlEvent(uint e, uint group);

    static ImageSource Take(IntPtr h)
    {
        if (h == IntPtr.Zero) return null;
        try { var b = Imaging.CreateBitmapSourceFromHIcon(h, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); b.Freeze(); return b; } finally { DestroyIcon(h); }
    }
    public static ImageSource Icon(string file, int index, int size)
    {
        IntPtr h; return SHDefExtractIconW(Path.Combine(Environment.SystemDirectory, file), index, 0, out h, IntPtr.Zero, (uint)size) == 0 ? Take(h) : null;
    }
    public static ImageSource DriveIcon(string root, out string name)
    {
        var i = new FileInfoW(); SHGetFileInfoW(root, 0, ref i, (uint)Marshal.SizeOf(i), 0x301); // icon, small, display name
        name = string.IsNullOrEmpty(i.Name) ? "(" + root.Substring(0, 2) + ")" : i.Name; return Take(i.Icon);
    }
    // A disk without a seek penalty is a solid state drive. Needs no administrator rights.
    public static bool IsSsd(string letter)
    {
        using (var h = CreateFileW(@"\\.\" + letter, 0, 3, IntPtr.Zero, 3, 0, IntPtr.Zero))
        {
            var o = new byte[12]; int got;
            return !h.IsInvalid && DeviceIoControl(h, 0x2D1400, new[] { 7, 0, 0 }, 12, o, o.Length, out got, IntPtr.Zero) && got >= 9 && o[8] == 0;
        }
    }
    public static string VolumeKey(string letter)
    {
        var b = new StringBuilder(64); if (!GetVolumeNameForVolumeMountPointW(letter + "\\", b, b.Capacity)) return null;
        var m = Regex.Match(b.ToString(), @"Volume\{[0-9A-Fa-f-]+\}"); return m.Success ? m.Value : null;
    }
    // Ctrl+C lets defrag.exe cancel the operation in the service; killing it would leave the service working.
    public static void CtrlC(int pid)
    {
        FreeConsole(); if (!AttachConsole(pid)) return;
        SetConsoleCtrlHandler(IntPtr.Zero, true); GenerateConsoleCtrlEvent(0, 0); System.Threading.Thread.Sleep(300); FreeConsole(); SetConsoleCtrlHandler(IntPtr.Zero, false);
    }
}

public class Plan
{
    public bool On = true;
    public string Every = "Automatic"; // Automatic, Daily, Weekly, Monthly
    public string Day = "Wednesday";   // a weekday, or a day of the month
    public int Hour = 1, Minute;
    public string Time { get { return new DateTime(2000, 1, 1, Hour, Minute, 0).ToString("h:mm tt", CultureInfo.InvariantCulture); } }
    public string Text
    {
        get
        {
            if (Every == "Daily") return "Run at " + Time + " every day";
            if (Every == "Weekly") return "Run at " + Time + " every " + Day;
            if (Every == "Monthly") return "Run at " + Time + " on day " + Day + " of every month";
            return "Run every week during Windows automatic maintenance";
        }
    }
}

// The schedule lives in the standard Windows task. Only its triggers, maintenance settings and Enabled flag are changed.
public static class Sched
{
    public const string Folder = @"\Microsoft\Windows\Defrag", Name = "ScheduledDefrag";
    static readonly XNamespace N = "http://schemas.microsoft.com/windows/2004/02/mit/task";
    static dynamic Open(string folder) { dynamic s = Activator.CreateInstance(Type.GetTypeFromProgID("Schedule.Service")); s.Connect(); return s.GetFolder(folder); }

    public static Plan Read(string folder, string name, out DateTime next)
    {
        dynamic t = Open(folder).GetTask(name); next = t.NextRunTime; return Parse((string)t.Xml, (bool)t.Enabled);
    }
    public static Plan Parse(string xml, bool on)
    {
        var p = new Plan { On = on }; var c = XDocument.Parse(xml).Descendants(N + "CalendarTrigger").FirstOrDefault();
        if (c == null) return p;
        DateTime at; if (DateTime.TryParse((string)c.Element(N + "StartBoundary"), CultureInfo.InvariantCulture, DateTimeStyles.None, out at)) { p.Hour = at.Hour; p.Minute = at.Minute; }
        if (c.Element(N + "ScheduleByDay") != null) p.Every = "Daily";
        else if (c.Element(N + "ScheduleByWeek") != null) { p.Every = "Weekly"; var d = c.Descendants(N + "DaysOfWeek").Elements().FirstOrDefault(); if (d != null) p.Day = d.Name.LocalName; }
        else if (c.Element(N + "ScheduleByMonth") != null) { p.Every = "Monthly"; p.Day = (string)c.Descendants(N + "Day").FirstOrDefault() ?? "1"; }
        return p;
    }
    public static string Change(string xml, Plan p)
    {
        var doc = XDocument.Parse(xml); var set = doc.Root.Element(N + "Settings"); var trig = doc.Root.Element(N + "Triggers");
        if (trig == null) { trig = new XElement(N + "Triggers"); set.AddBeforeSelf(trig); }
        trig.RemoveNodes(); set.Elements(N + "MaintenanceSettings").Remove(); set.Elements(N + "Enabled").Remove();
        set.Add(new XElement(N + "Enabled", p.On));
        if (p.Every == "Automatic") set.Add(new XElement(N + "MaintenanceSettings", new XElement(N + "Period", "P7D"), new XElement(N + "Deadline", "P1M")));
        else
        {
            XElement how = p.Every == "Daily" ? new XElement(N + "ScheduleByDay", new XElement(N + "DaysInterval", 1))
                : p.Every == "Weekly" ? new XElement(N + "ScheduleByWeek", new XElement(N + "DaysOfWeek", new XElement(N + p.Day)), new XElement(N + "WeeksInterval", 1))
                : new XElement(N + "ScheduleByMonth", new XElement(N + "DaysOfMonth", new XElement(N + "Day", p.Day)), new XElement(N + "Months", CultureInfo.InvariantCulture.DateTimeFormat.MonthNames.Where(m => m != "").Select(m => new XElement(N + m))));
            trig.Add(new XElement(N + "CalendarTrigger", new XElement(N + "StartBoundary", DateTime.Today.AddHours(p.Hour).AddMinutes(p.Minute).ToString("s")), new XElement(N + "Enabled", true), how));
        }
        return doc.ToString();
    }
    public static void Write(string folder, string name, Plan p)
    {
        dynamic f = Open(folder); string xml = f.GetTask(name).Xml;
        f.RegisterTask(name, Change(xml, p), 4, null, null, 5, null); // update an existing task, service account
    }
}

class App
{
    readonly Window w = Load("Main.xaml");
    readonly bool admin = new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator);
    Process running; bool stopping;

    static Window Load(string res) { using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(res)) return (Window)XamlReader.Load(s); }
    T F<T>(string n) where T : class { return (T)w.FindName(n); }
    ListView List { get { return F<ListView>("Disks"); } }
    Disk Current { get { return List.SelectedItem as Disk; } }

    App(string[] a)
    {
        w.Icon = Native.Icon("dfrgui.exe", 0, 32); F<Image>("Clock").Source = Native.Icon("timedate.cpl", 0, 64) ?? w.Icon;
        foreach (var n in new[] { "Shield1", "Shield2", "Shield3" }) { var i = F<Image>(n); if (admin) i.Visibility = Visibility.Collapsed; else i.Source = Native.Icon("imageres.dll", -78, 16); }
        F<Button>("CloseBtn").Click += (s, e) => w.Close();
        F<Button>("Configure").Click += (s, e) => { if (admin) Configure(); else Elevate("/schedule"); };
        F<Button>("Analyze").Click += (s, e) => { if (running != null) Stop(); else if (Current != null) Start(Current, true); };
        F<Button>("Optimize").Click += (s, e) => { if (Current != null) Start(Current, false); };
        List.SelectionChanged += (s, e) => Buttons();
        w.Closing += (s, e) => { if (running != null) Stop(); };
        Fill(); ShowSchedule();
        string op = a.Length > 0 ? a[0].ToLowerInvariant() : "", letter = a.Select(x => x.TrimEnd('\\').ToUpperInvariant()).FirstOrDefault(x => Regex.IsMatch(x, "^[A-Z]:$"));
        if (letter != null) List.SelectedItem = List.Items.Cast<Disk>().FirstOrDefault(d => d.Letter == letter) ?? List.SelectedItem;
        w.ContentRendered += (s, e) =>
        {
            if (!admin) return;
            if (op == "/schedule") Configure(); else if (letter != null && Current != null && Current.Letter == letter && (op == "/analyze" || op == "/defrag")) Start(Current, op == "/analyze");
        };
    }

    void Elevate(string args)
    {
        try { Process.Start(new ProcessStartInfo(Assembly.GetExecutingAssembly().Location, args) { UseShellExecute = true, Verb = "runas" }); w.Close(); } catch (Win32Exception) { } // the prompt was cancelled
    }

    void Fill()
    {
        var l = new List<Disk>();
        foreach (var d in DriveInfo.GetDrives())
        {
            try
            {
                if (d.DriveType != DriveType.Fixed || !d.IsReady || !Regex.IsMatch(d.DriveFormat, "^(NTFS|ReFS|exFAT|FAT32)$")) continue;
                string name, letter = d.Name.Substring(0, 2); var icon = Native.DriveIcon(d.Name, out name);
                l.Add(new Disk { Letter = letter, Name = name, Icon = icon, Ssd = Native.IsSsd(letter), Last = LastRun(letter) });
            }
            catch (IOException) { } catch (UnauthorizedAccessException) { }
        }
        List.ItemsSource = l; if (l.Count > 0) List.SelectedIndex = 0; Buttons();
    }

    // Windows keeps the result of the last run per volume; the time is a local SYSTEMTIME.
    static string LastRun(string letter)
    {
        string key = Native.VolumeKey(letter); if (key == null) return "Never run";
        using (var k = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Microsoft\Dfrg\Statistics\" + key))
        {
            var b = k == null ? null : k.GetValue("LastRunTime") as byte[]; if (b == null || b.Length < 16) return "Never run";
            Func<int, int> n = i => BitConverter.ToUInt16(b, i * 2); if (n(0) < 2000) return "Never run";
            return new DateTime(n(0), n(1), n(3), n(4), n(5), n(6)).ToString("g") + " (" + k.GetValue("LastRunPercentFragmentation", 0) + "% fragmented)";
        }
    }

    void ShowSchedule()
    {
        var title = F<TextBlock>("SchedTitle"); var text = F<TextBlock>("SchedText");
        try
        {
            DateTime next; var p = Sched.Read(Sched.Folder, Sched.Name, out next);
            title.Text = p.On ? "Scheduled defragmentation is turned on" : "Scheduled defragmentation is turned off";
            text.Text = !p.On ? "Your disks are not defragmented automatically." : p.Text + (p.Every != "Automatic" && next.Year > 2000 ? "\nNext scheduled run: " + next.ToString("g") : "");
        }
        catch (Exception e) { title.Text = "The schedule can't be read"; text.Text = e.Message; F<Button>("Configure").IsEnabled = false; }
    }

    void Buttons()
    {
        var d = Current; bool run = running != null;
        F<AccessText>("AnalyzeText").Text = run ? "_Stop operation" : "_Analyze disk"; F<Button>("Analyze").IsEnabled = run ? !stopping : d != null;
        F<AccessText>("OptimizeText").Text = d != null && d.Ssd ? "_Optimize disk" : "_Defragment disk"; F<Button>("Optimize").IsEnabled = !run && d != null;
        F<Button>("Configure").IsEnabled = !run; List.IsEnabled = !run;
        F<TextBlock>("Note").Text = d != null && d.Ssd
            ? "Only disks that can be defragmented are shown.\nThis disk is a solid state drive, so it doesn't need to be defragmented. Optimize disk tells the drive which space is free (TRIM)."
            : "Only disks that can be defragmented are shown.\nTo best determine if your disks need to be defragmented right now, you need to first analyze your disks.";
    }

    async void Start(Disk d, bool analyze)
    {
        if (running != null) return;
        if (!admin) { Elevate((analyze ? "/analyze " : "/defrag ") + d.Letter); return; }
        string verb = analyze ? "Analyzing" : d.Ssd ? "Optimizing" : "Defragmenting", tail = "";
        try
        {
            var si = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "defrag.exe"), d.Letter + (analyze ? " /A" : d.Ssd ? " /L" : " /D") + " /U /V") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true };
            stopping = false; running = Process.Start(si); d.Progress = verb + "..."; Buttons(); var p = running;
            var ui = new Progress<string>(s => { if (running == p && !stopping) d.Progress = s; });
            await Task.Run(() =>
            {
                var b = new StringBuilder(); int c; string shown = null;
                while ((c = p.StandardOutput.Read()) >= 0)
                {
                    if (c != '\r' && c != '\n') { b.Append((char)c); continue; }
                    string s = b.ToString().Trim(); b.Clear(); if (s == "") continue;
                    var m = Regex.Match(s, @"(\d+)%\s+complete"); 
                    if (m.Success) { s = verb + "... " + m.Groups[1].Value + "%"; if (s != shown) ((IProgress<string>)ui).Report(shown = s); } else tail = s;
                }
                p.WaitForExit();
            });
            int code = p.ExitCode; running = null; bool stopped = stopping; stopping = false; p.Dispose();
            d.Last = LastRun(d.Letter); d.Progress = stopped ? "Stopped" : code == 0 ? (analyze ? "Analysis complete" : d.Ssd ? "Optimization complete" : "Defragmentation complete") : "Error";
            Buttons(); if (code != 0 && !stopped) MessageBox.Show(w, tail == "" ? "defrag.exe returned error " + code + "." : tail, w.Title, MessageBoxButton.OK, MessageBoxImage.Error);
        }
        catch (Win32Exception e) { running = null; d.Progress = "Error"; Buttons(); MessageBox.Show(w, e.Message, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); }
    }

    void Stop()
    {
        var p = running; if (p == null || stopping) return; stopping = true; if (Current != null) Current.Progress = "Stopping..."; Buttons();
        try { Native.CtrlC(p.Id); } catch (InvalidOperationException) { }
    }

    void Configure()
    {
        DateTime next; Plan p; try { p = Sched.Read(Sched.Folder, Sched.Name, out next); } catch (Exception e) { MessageBox.Show(w, e.Message, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); return; }
        var dlg = Load("Schedule.xaml"); dlg.Owner = w; dlg.Icon = w.Icon;
        var on = (CheckBox)dlg.FindName("On"); var fields = (Grid)dlg.FindName("Fields"); var freq = (ComboBox)dlg.FindName("Frequency"); var day = (ComboBox)dlg.FindName("Day"); var time = (ComboBox)dlg.FindName("Time");
        foreach (var s in new[] { "Automatic", "Daily", "Weekly", "Monthly" }) freq.Items.Add(s == "Automatic" ? "Automatic (weekly maintenance)" : s);
        var keys = new[] { "Automatic", "Daily", "Weekly", "Monthly" };
        for (int h = 0; h < 24; h++) time.Items.Add(new Plan { Hour = h }.Time);
        if (!time.Items.Contains(p.Time)) time.Items.Add(p.Time);
        time.SelectedItem = p.Time;
        Action sync = () =>
        {
            string k = keys[freq.SelectedIndex]; day.Items.Clear();
            if (k == "Weekly") foreach (var x in Enum.GetNames(typeof(DayOfWeek))) day.Items.Add(x); else if (k == "Monthly") for (int i = 1; i <= 28; i++) day.Items.Add(i.ToString());
            if (day.Items.Count > 0) { day.SelectedItem = p.Day; if (day.SelectedIndex < 0) day.SelectedIndex = k == "Weekly" ? 3 : 0; }
            day.IsEnabled = day.Items.Count > 0; time.IsEnabled = k != "Automatic";
        };
        freq.SelectionChanged += (s, e) => sync(); freq.SelectedIndex = Array.IndexOf(keys, p.Every);
        on.IsChecked = p.On; fields.IsEnabled = p.On; on.Click += (s, e) => fields.IsEnabled = on.IsChecked == true;
        ((Button)dlg.FindName("Ok")).Click += (s, e) => dlg.DialogResult = true;
        if (dlg.ShowDialog() != true) return;
        var at = DateTime.ParseExact((string)time.SelectedItem, "h:mm tt", CultureInfo.InvariantCulture);
        var n = new Plan { On = on.IsChecked == true, Every = keys[freq.SelectedIndex], Day = day.SelectedItem as string ?? p.Day, Hour = at.Hour, Minute = at.Minute };
        try { Sched.Write(Sched.Folder, Sched.Name, n); } catch (Exception e) { MessageBox.Show(w, "The schedule couldn't be changed.\n\n" + e.Message, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); }
        ShowSchedule();
    }

    [STAThread]
    static void Main(string[] a)
    {
        var app = new Application();
        try { app.Resources.MergedDictionaries.Add(new ResourceDictionary { Source = new Uri("/PresentationFramework.Aero, Version=4.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35;component/themes/aero.normalcolor.xaml", UriKind.Relative) }); } catch { }
        app.DispatcherUnhandledException += (s, e) => { MessageBox.Show(e.Exception.Message, "Disk Defragmenter", MessageBoxButton.OK, MessageBoxImage.Error); e.Handled = true; };
        app.Run(new App(a).w);
    }
}
