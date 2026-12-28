// "Get Programs" and "Windows Update" in the look of the Windows 7 Control Panel.
// Programs come from winget, updates from the documented Windows Update Agent COM interface.
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Microsoft.Win32;

class Prog : INotifyPropertyChanged
{
    string status = "";
    public string Name { get; set; }
    public string Id { get; set; }
    public string Version { get; set; }
    public string Available { get; set; }
    public string Source { get; set; }
    public ImageSource Icon { get; set; }
    public string Publisher { get { return Source == "msstore" ? "Microsoft Store" : (Id ?? "").Split('.')[0]; } }
    public string Status { get { return status; } set { status = value; if (PropertyChanged != null) PropertyChanged(this, new PropertyChangedEventArgs("Status")); } }
    public event PropertyChangedEventHandler PropertyChanged;
}

class Upd
{
    public bool On { get; set; }
    public string Title { get; set; }
    public string Kind { get; set; }
    public string Size { get; set; }
    public string Id { get; set; }
}

static class Winget
{
    static readonly string Exe = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Microsoft\WindowsApps\winget.exe");
    public static bool Present { get { return File.Exists(Exe); } }
    public static bool GoodId(string id) { return id != null && Regex.IsMatch(id, @"^[A-Za-z0-9][A-Za-z0-9._+\-]*$"); }

    // Runs winget without a console. Every value that comes from outside is checked with GoodId or cleaned by Quote.
    public static Task<Tuple<int, string>> Run(string args, Action<string> line = null)
    {
        return Task.Run(() =>
        {
            var si = new ProcessStartInfo(Exe, args + " --disable-interactivity") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 };
            var all = new StringBuilder();
            using (var p = Process.Start(si))
            {
                string s;
                while ((s = p.StandardOutput.ReadLine()) != null)
                {
                    int cr = s.TrimEnd('\r').LastIndexOf('\r');
                    if (cr >= 0) s = s.TrimEnd('\r').Substring(cr + 1);
                    all.AppendLine(s);
                    if (line != null && s.Trim().Length > 3) line(s.Trim());
                }
                p.WaitForExit();
                return Tuple.Create(p.ExitCode, all.ToString());
            }
        });
    }

    public static string Quote(string s) { return "\"" + Regex.Replace(s, "[\"\\\\\\p{Cc}]", " ").Trim() + "\""; }

    static int Wide(char c) { return c >= 0x1100 && (c <= 0x115F || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE6F) || (c >= 0xFF00 && c <= 0xFF60)) ? 2 : 1; }
    static string Cut(string s, int from, int to)
    {
        int w = 0; var b = new StringBuilder();
        foreach (char c in s) { if (w >= from && w < to) b.Append(c); w += Wide(c); }
        return b.ToString().Trim();
    }

    // winget prints a fixed-width table: a header, a line of dashes, then the rows.
    public static List<Prog> Table(string text, string source)
    {
        var res = new List<Prog>(); var lines = text.Split('\n').Select(l => l.TrimEnd('\r')).ToArray();
        int d = Array.FindIndex(lines, l => l.Length > 10 && l.All(c => c == '-'));
        if (d < 1) return res;
        var cols = Regex.Matches(lines[d - 1], @"\S+").Cast<Match>().Select(m => Tuple.Create(m.Value, m.Index)).ToList();
        if (cols.Count < 3) return res;
        for (int i = d + 1; i < lines.Length; i++)
        {
            var v = new Dictionary<string, string>();
            for (int c = 0; c < cols.Count; c++) v[cols[c].Item1] = Cut(lines[i], cols[c].Item2, c + 1 < cols.Count ? cols[c + 1].Item2 : int.MaxValue);
            string id = v[cols[1].Item1];
            if (!GoodId(id)) continue;
            res.Add(new Prog { Name = v[cols[0].Item1], Id = id, Version = v[cols[2].Item1], Available = v.ContainsKey("Available") ? v["Available"] : "", Source = source });
        }
        return res;
    }
}

static class Native
{
    [StructLayout(LayoutKind.Sequential)] public struct Margins { public int L, R, T, B; }
    [StructLayout(LayoutKind.Sequential)] public struct WtaOptions { public uint Flags, Mask; }
    [DllImport("dwmapi.dll")] public static extern int DwmExtendFrameIntoClientArea(IntPtr h, ref Margins m);
    [DllImport("uxtheme.dll")] public static extern int SetWindowThemeAttribute(IntPtr h, int kind, ref WtaOptions o, uint size);
    [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern uint SHDefExtractIconW(string file, int index, uint flags, out IntPtr large, IntPtr small, uint size);
    [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)] static extern int SHLoadIndirectString(string from, StringBuilder to, int size, IntPtr none);
    public static string Text(string s) { var b = new StringBuilder(300); return s != null && s.StartsWith("@") ? (SHLoadIndirectString(s, b, b.Capacity, IntPtr.Zero) == 0 ? b.ToString() : "") : s; }
    [DllImport("user32.dll")] static extern bool DestroyIcon(IntPtr h);
    public static ImageSource Icon(string file, int index, int size)
    {
        IntPtr h;
        if (SHDefExtractIconW(Path.Combine(Environment.SystemDirectory, file), index, 0, out h, IntPtr.Zero, (uint)size) != 0 || h == IntPtr.Zero) return null;
        try { var b = Imaging.CreateBitmapSourceFromHIcon(h, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); b.Freeze(); return b; }
        finally { DestroyIcon(h); }
    }

    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int L, T, R, B; }
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [StructLayout(LayoutKind.Sequential)] struct BitmapInfo { public int Type, W, H, Stride; public short Planes, Bpp; public IntPtr Bits; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr LoadLibraryExW(string f, IntPtr z, uint flags);
    [DllImport("kernel32.dll")] static extern bool FreeLibrary(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr LoadImageW(IntPtr h, IntPtr name, uint type, int x, int y, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "LoadImageW")] static extern IntPtr LoadImageFile(IntPtr h, string file, uint type, int x, int y, uint flags);
    [DllImport("gdi32.dll")] static extern int GetObjectW(IntPtr h, int size, ref BitmapInfo b);

    // Pictures of the Explorer navigation bar are strips with equal cells in ExplorerFrame.dll.
    // The Explorer mod keeps versions enlarged with Real-ESRGAN for high DPI (aerexplorer-hidpi\<dpi>\<id>.bmp): "art" is that id, used when there is one for this scale.
    public static ImageSource[] Strip(int id, int cells, int art = 0, int dpi = 96)
    {
        string file = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), @"Windhawk\aerexplorer-hidpi\" + dpi + "\\" + art + ".bmp"); bool own = art != 0 && File.Exists(file);
        var res = new ImageSource[cells]; IntPtr m = LoadLibraryExW(Path.Combine(Environment.SystemDirectory, "ExplorerFrame.dll"), IntPtr.Zero, 0x22), h = own ? LoadImageFile(IntPtr.Zero, file, 0, 0, 0, 0x2010) : m == IntPtr.Zero ? m : LoadImageW(m, (IntPtr)id, 0, 0, 0, 0x2000);
        if (h != IntPtr.Zero)
        {
            var b = new BitmapInfo(); GetObjectW(h, Marshal.SizeOf(b), ref b);
            if (b.Bpp == 32 && b.Bits != IntPtr.Zero)
            {
                int row = b.W * 4; var px = new byte[row * b.H]; for (int y = 0; y < b.H; y++) Marshal.Copy(IntPtr.Add(b.Bits, (b.H - 1 - y) * b.Stride), px, y * row, row); // stored bottom up
                bool plain = false; for (int i = 0; i < px.Length && !plain; i += 4) plain = Math.Max(px[i], Math.Max(px[i + 1], px[i + 2])) > px[i + 3]; // a color above its alpha: not premultiplied
                var all = BitmapSource.Create(b.W, b.H, 96, 96, plain ? PixelFormats.Bgra32 : PixelFormats.Pbgra32, null, px, row); int w = b.W / cells;
                for (int i = 0; i < cells; i++) { var c = new CroppedBitmap(all, new Int32Rect(i * w, 0, w, b.H)); c.Freeze(); res[i] = c; }
            }
            DeleteObject(h);
        }
        if (m != IntPtr.Zero) FreeLibrary(m); return res;
    }

    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out Rect r);
    [DllImport("user32.dll")] public static extern IntPtr SetFocus(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetAncestor(IntPtr h, uint f);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int MessageBoxW(IntPtr h, string text, string title, uint f);
    [StructLayout(LayoutKind.Sequential)] public struct CopyData { public IntPtr What; public int Size; public IntPtr Data; }
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h, uint m, IntPtr w, ref CopyData l, uint f, uint ms, out IntPtr r);
    public static bool SendText(IntPtr h, int what, string s)
    {
        IntPtr p = Marshal.StringToHGlobalUni(s), r; try { var c = new CopyData { What = (IntPtr)what, Size = (s.Length + 1) * 2, Data = p }; return SendMessageTimeoutW(h, 0x4A, IntPtr.Zero, ref c, 2, 3000, out r) != IntPtr.Zero && r == (IntPtr)1; } finally { Marshal.FreeHGlobal(p); }
    }
    public static string ClassOf(IntPtr h) { var s = new StringBuilder(64); GetClassNameW(h, s, 64); return s.ToString(); }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out Rect r);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int t, uint flags);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] public static extern bool IsZoomed(IntPtr h);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    public static HashSet<IntPtr> Folders()
    {
        var o = new HashSet<IntPtr>(); EnumProc p = (h, l) => { var c = new StringBuilder(32); GetClassNameW(h, c, 32); if (c.ToString() == "CabinetWClass") o.Add(h); return true; };
        EnumWindows(p, IntPtr.Zero); GC.KeepAlive(p); return o;
    }
}

class Shell
{
    const string Key = @"Software\Win7Tools\GetPrograms";
    readonly Window w;
    readonly ObservableCollection<Prog> items = new ObservableCollection<Prog>();
    readonly ImageSource small = Native.Icon("appwiz.cpl", -1500, 32), big = Native.Icon("appwiz.cpl", -1500, 96);
    readonly List<string> past = new List<string>(), future = new List<string>();
    readonly DispatcherTimer pick = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(350) };
    Dictionary<string, Prog> installed = new Dictionary<string, Prog>(StringComparer.OrdinalIgnoreCase);
    string page = ""; int turn; bool working; string web; Action uAction;
    readonly IntPtr host; HwndSource inner; // inside a Control Panel window: Explorer's window for the page, and ours in it

    static readonly string[,] Popular = {
        {"7-Zip","7zip.7zip"},{"Audacity","Audacity.Audacity"},{"Discord","Discord.Discord"},{"Everything","voidtools.Everything"},{"GIMP","GIMP.GIMP.3"},{"Google Chrome","Google.Chrome"},
        {"IrfanView","IrfanSkiljan.IrfanView"},{"KeePassXC","KeePassXCTeam.KeePassXC"},{"LibreOffice","TheDocumentFoundation.LibreOffice"},{"Mozilla Firefox","Mozilla.Firefox"},
        {"Notepad++","Notepad++.Notepad++"},{"OBS Studio","OBSProject.OBSStudio"},{"paint.net","dotPDN.PaintDotNet"},{"qBittorrent","qBittorrent.qBittorrent"},{"ShareX","ShareX.ShareX"},
        {"Spotify","Spotify.Spotify"},{"Steam","Valve.Steam"},{"Telegram Desktop","Telegram.TelegramDesktop"},{"VLC media player","VideoLAN.VLC"} };

    T F<T>(string n) where T : class { return (T)w.FindName(n); }
    Button B(string n) { return F<Button>(n); }
    TextBlock T(string n) { return F<TextBlock>(n); }
    static void Show(UIElement e, bool on) { e.Visibility = on ? Visibility.Visible : Visibility.Collapsed; }

    const string ControlPanel = "::{26EE0668-A00A-44D7-9371-BEB064C98683}";

    public bool Working { get { return working; } }
    public bool Gone { get { return inner == null || inner.IsDisposed; } }
    public void Reopen(string p) { if (!working) Open(p, false); }

    // The page without the window around it, as a child of Explorer's window.
    void Embed(string start)
    {
        w.Tag = host; var root = (Grid)w.Content; w.Content = null; root.Resources = w.Resources;
        System.Windows.Documents.TextElement.SetFontFamily(root, w.FontFamily); System.Windows.Documents.TextElement.SetFontSize(root, w.FontSize); root.UseLayoutRounding = root.SnapsToDevicePixels = true;
        Show(F<Grid>("NavRow"), false); root.RowDefinitions[0].Height = new GridLength(0); F<Border>("Body").BorderThickness = new Thickness(0);
        var box = F<Border>("SearchBox"); F<Grid>("NavRow").Children.Remove(box); box.Width = 207; box.Margin = new Thickness(16, 0, 0, 0); box.BorderBrush = new SolidColorBrush(Color.FromRgb(0xAB, 0xB7, 0xC6)); DockPanel.SetDock(box, Dock.Right); F<DockPanel>("Head").Children.Insert(0, box);
        Native.Rect r; Native.GetClientRect(host, out r);
        inner = new HwndSource(new HwndSourceParameters("Win7Programs page", r.R, r.B) { ParentWindow = host, WindowStyle = 0x56000000, PositionX = 0, PositionY = 0 }); // child, visible, clips
        inner.AddHook((IntPtr h, int m, IntPtr a, IntPtr b, ref bool done) => { if (m == 0x8002) { Native.SetFocus(h); done = true; } return IntPtr.Zero; });
        inner.Disposed += delegate { turn++; }; inner.RootVisual = root;
        Native.GetClientRect(host, out r); Native.SetWindowPos(inner.Handle, IntPtr.Zero, 0, 0, r.R, r.B, 0x14);
        Open(start, false); if (!start.StartsWith("update")) LoadInstalled();
    }
    // Asks Explorer to move this same window to another page.
    void Move(string p) { Native.SendText(host, 2, p); }

    // Message boxes of an embedded page belong to the Explorer window.
    static class MessageBox
    {
        public static MessageBoxResult Show(Window w, string text, string title, MessageBoxButton b, MessageBoxImage i)
        {
            return w.Tag is IntPtr ? (MessageBoxResult)Native.MessageBoxW(Native.GetAncestor((IntPtr)w.Tag, 2), text, title, (uint)b | (uint)i | 0x10000) : System.Windows.MessageBox.Show(w, text, title, b, i);
        }
    }

    public Shell(string start, bool replace, IntPtr parent = default(IntPtr))
    {
        host = parent;
        using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("Main.xaml")) w = (Window)XamlReader.Load(s);
        w.Icon = big; F<Image>("CrumbIcon").Source = small; F<Image>("DIcon").Source = big;
        w.SourceInitialized += delegate { Glass(); };
        F<Grid>("NavRow").MouseLeftButtonDown += (s, e) => { if (e.ClickCount == 2) w.WindowState = w.WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized; else w.DragMove(); };
        Nav("Back", 1); Nav("Forward", 2); Bar(); if (replace) TakePlace();
        F<ListView>("List").ItemsSource = items;
        F<ListView>("List").SelectionChanged += delegate { pick.Stop(); pick.Start(); Buttons(); };
        F<ListView>("List").MouseDoubleClick += delegate { if (B("BInstall").IsVisible && B("BInstall").IsEnabled) Change("install"); else if (B("BUpdate").IsEnabled) Change("upgrade"); };
        pick.Tick += delegate { pick.Stop(); Details(); };
        var box = F<TextBox>("Search");
        box.TextChanged += delegate { Show(T("SearchHint"), box.Text == ""); };
        box.KeyDown += (s, e) => { if (e.Key == Key_.Enter) DoSearch(); };
        On("Go", DoSearch);
        On("Back", () => { future.Add(page); string p = past[past.Count - 1]; past.RemoveAt(past.Count - 1); Open(p, false); });
        On("Forward", () => { past.Add(page); string p = future[future.Count - 1]; future.RemoveAt(future.Count - 1); Open(p, false); });
        On("CpHome", () => InPlace(ControlPanel)); On("CrumbRoot", () => InPlace(ControlPanel));
        On("TGet", () => Go("get")); On("TInstalled", () => Go("installed")); On("TFeatures", () => Launch("optionalfeatures.exe", ""));
        On("TStore", () => { string q = box.Text.Trim(); if (q == "") { MessageBox.Show(w, "Type what you are looking for in the search box, and then click Search the Microsoft Store.", "Get Programs", MessageBoxButton.OK, MessageBoxImage.Information); box.Focus(); } else Go("store:" + q); });
        On("SeeAlso", () => Go(page.StartsWith("update") ? "get" : "update"));
        On("SeeInstalled", () => InPlace("::{26EE0668-A00A-44D7-9371-BEB064C98683}\\8\\::{7b81be6a-ce2b-4676-a29e-eb907a5126c5}\\::{d450a8a1-9568-45c7-9c0e-b4f9fb4537bd}"));
        On("BInstall", () => Change("install")); On("BUninstall", () => Change("uninstall")); On("BUpdate", () => Change("upgrade")); On("DUpdate", () => Change("upgrade"));
        On("BWeb", () => { if (web != null) Launch(web, ""); });
        On("UCheck", () => { if (page != "update") Go("update"); else UpdCheck(); }); On("UHistory", () => Go("updatehistory"));
        On("UAction", () => { if (uAction != null) uAction(); });
        w.Closing += (s, e) => { if (working && MessageBox.Show(w, "A program is still being installed or removed. Close this window anyway?", w.Title, MessageBoxButton.YesNo, MessageBoxImage.Warning) != MessageBoxResult.Yes) e.Cancel = true; };
        if (host != IntPtr.Zero) { Embed(start); return; }
        w.Loaded += delegate { Open(start, false); if (!start.StartsWith("update")) LoadInstalled(); };
    }

    static class Key_ { public const System.Windows.Input.Key Enter = System.Windows.Input.Key.Return; }
    public Window Window { get { return w; } }
    void On(string n, Action a) { B(n).Click += delegate { a(); }; }
    // The plate under Back and Forward (with the arrow of the recent pages list), Refresh, the address arrow and the magnifier.
    void Bar()
    {
        var plate = Native.Strip(589, 4, 280, Dpi); var icons = Native.Strip(Dpi == 192 ? 320 : 323, 4); var r = B("Recent");
        F<Image>("RefreshIcon").Source = icons[2]; F<Image>("PlacesIcon").Source = icons[3]; F<Image>("GoIcon").Source = Native.Strip(34562, 1)[0];
        Action set = () => F<Image>("NavPlate").Source = plate[!r.IsEnabled ? 0 : r.IsPressed ? 3 : r.IsMouseOver ? 2 : 1];
        r.IsEnabledChanged += delegate { set(); }; r.MouseEnter += delegate { set(); }; r.MouseLeave += delegate { set(); };
        DependencyPropertyDescriptor.FromProperty(System.Windows.Controls.Primitives.ButtonBase.IsPressedProperty, typeof(Button)).AddValueChanged(r, delegate { set(); }); set();
        On("Refresh", () => { if (!working && !page.StartsWith("updateinstall")) Open(page, false); });
        On("Places", () => Menu(B("Places"), new[] { "get", "installed", "update", "updatehistory" }.Select(p => Tuple.Create(p, p == page, (Action)(() => Go(p))))));
        On("Recent", () =>
        {
            var l = past.Concat(new[] { page }).Concat(Enumerable.Reverse(future)).ToList(); int at = past.Count;
            Menu(r, l.Select((p, i) => Tuple.Create(p, i == at, (Action)(() => { if (i == at) return; past.Clear(); past.AddRange(l.Take(i)); future.Clear(); future.AddRange(Enumerable.Reverse(l.Skip(i + 1))); Open(p, false); }))).Reverse());
        });
    }
    void Menu(Button at, IEnumerable<Tuple<string, bool, Action>> l)
    {
        var m = new ContextMenu { PlacementTarget = at, Placement = System.Windows.Controls.Primitives.PlacementMode.Bottom };
        foreach (var x in l) { var a = x.Item3; var i = new MenuItem { Header = Title(x.Item1).Replace("_", "__"), IsChecked = x.Item2 }; i.Click += delegate { a(); }; m.Items.Add(i); }
        m.IsOpen = true;
    }
    static string Title(string p)
    {
        return p.StartsWith("cp:") ? "Control Panel" : p == "installed" ? "Installed Programs" : p == "updatehistory" ? "Update History" : p.StartsWith("update") ? "Windows Update"
            : p.StartsWith("find:") ? "Search: " + p.Substring(5) : p.StartsWith("store:") ? "Microsoft Store: " + p.Substring(6) : "Get Programs";
    }

    static readonly int Dpi = SystemDpi(); static int SystemDpi() { using (var g = System.Drawing.Graphics.FromHwnd(IntPtr.Zero)) return (int)g.DpiX; }
    void Nav(string n, int part)
    {
        var b = B(n); var i = (Image)b.Content; var s = new[] { 577, 578, 581, 579 }.Select(x => Native.Strip(x == 581 ? 588 : x + 8, 2, x, Dpi)[part - 1]).ToArray(); // normal, hot, pressed, disabled;
        Action set = () => i.Source = s[!b.IsEnabled ? 3 : b.IsPressed ? 2 : b.IsMouseOver ? 1 : 0];
        b.IsEnabledChanged += delegate { set(); }; b.MouseEnter += delegate { set(); }; b.MouseLeave += delegate { set(); };
        DependencyPropertyDescriptor.FromProperty(System.Windows.Controls.Primitives.ButtonBase.IsPressedProperty, typeof(Button)).AddValueChanged(b, delegate { set(); }); set();
    }

    // Opens a Control Panel page where this window is and closes this window, as if it had moved to that page.
    async void InPlace(string path)
    {
        if (host != IntPtr.Zero) { Move("cp:" + path); return; }
        var known = Native.Folders(); var me = new WindowInteropHelper(w).Handle; bool max = w.WindowState == WindowState.Maximized;
        try { dynamic sh = Activator.CreateInstance(Type.GetTypeFromProgID("Shell.Application")); sh.Open("shell:" + path); } catch (Exception e) { MessageBox.Show(w, e.Message, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); return; }
        IntPtr h = IntPtr.Zero;
        for (int i = 0; i < 400 && h == IntPtr.Zero; i++) { await Task.Delay(10); h = Native.Folders().FirstOrDefault(x => !known.Contains(x)); }
        if (h == IntPtr.Zero) return;
        Native.Rect r; Native.GetWindowRect(me, out r); if (max) { var b = w.RestoreBounds; var m = PresentationSource.FromVisual(w).CompositionTarget.TransformToDevice; r = new Native.Rect { L = (int)(b.Left * m.M11), T = (int)(b.Top * m.M22), R = (int)(b.Right * m.M11), B = (int)(b.Bottom * m.M22) }; }
        for (int i = 0, seen = 0; i < 200 && seen < 5; i++) { Native.SetWindowPos(h, IntPtr.Zero, r.L, r.T, r.R - r.L, r.B - r.T, 0x14); if (Native.IsWindowVisible(h)) seen++; await Task.Delay(15); }
        if (max) Native.ShowWindow(h, 3);
        Native.SetForegroundWindow(h); if (!working) w.Close();
    }

    // Started from a Control Panel window: take its place and size, and let Back return to its page.
    void TakePlace()
    {
        try
        {
            IntPtr f = Native.GetForegroundWindow(); if (!Native.Folders().Contains(f)) return;
            dynamic sh = Activator.CreateInstance(Type.GetTypeFromProgID("Shell.Application")); string path = null;
            foreach (dynamic x in sh.Windows()) { try { if ((long)x.HWND == f.ToInt64()) path = x.Document.Folder.Self.Path; } catch (Exception) { } }
            if (path == null || !path.StartsWith(ControlPanel, StringComparison.OrdinalIgnoreCase)) return;
            Native.Rect r; if (!Native.GetWindowRect(f, out r)) return; bool max = Native.IsZoomed(f); past.Add("cp:" + path);
            if (!max) w.SourceInitialized += delegate { Native.SetWindowPos(new WindowInteropHelper(w).Handle, IntPtr.Zero, r.L, r.T, r.R - r.L, r.B - r.T, 0x14); }; else w.WindowState = WindowState.Maximized;
            w.ContentRendered += delegate { Native.PostMessageW(f, 0x10, IntPtr.Zero, IntPtr.Zero); };
        }
        catch (Exception) { } // then this window simply opens on its own
    }

    void Launch(string f, string a) { try { Process.Start(new ProcessStartInfo(f, a) { UseShellExecute = true }); } catch (Exception e) { MessageBox.Show(w, e.Message, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); } }

    void Glass()
    {
        var src = (HwndSource)PresentationSource.FromVisual(w);
        src.CompositionTarget.BackgroundColor = Colors.Transparent;
        var m = new Native.Margins { T = (int)Math.Ceiling(33 * src.CompositionTarget.TransformToDevice.M22) };
        if (Native.DwmExtendFrameIntoClientArea(src.Handle, ref m) != 0) w.Background = SystemColors.GradientActiveCaptionBrush;
        var line = new Thickness(1 / src.CompositionTarget.TransformToDevice.M11); foreach (var n in new[] { "AddressBox", "SearchBox", "Body" }) F<Border>(n).BorderThickness = line; // one pixel at any scale
        var o = new Native.WtaOptions { Flags = 3, Mask = 3 }; // no caption text or icon, like Explorer
        Native.SetWindowThemeAttribute(src.Handle, 1, ref o, 8);
    }

    void Go(string p) { if (p == page) { Open(p, false); return; } if (host != IntPtr.Zero) { Move(p); return; } past.Add(page); future.Clear(); Open(p, false); }
    void DoSearch() { string q = F<TextBox>("Search").Text.Trim(); Go(q == "" ? "get" : (page.StartsWith("store:") ? "store:" : "find:") + q); }

    async void Open(string p, bool quiet)
    {
        if (p.StartsWith("cp:")) { InPlace(p.Substring(3)); return; }
        page = p; int me = ++turn; bool upd = p.StartsWith("update");
        B("Back").IsEnabled = past.Count > 0; B("Forward").IsEnabled = future.Count > 0; B("Recent").IsEnabled = past.Count + future.Count > 0;
        Show(F<UIElement>("PagePrograms"), !upd); Show(F<UIElement>("PageUpdate"), upd);
        Show(F<UIElement>("TasksPrograms"), !upd); Show(F<UIElement>("TasksUpdate"), upd);
        B("SeeAlso").Content = upd ? "Get programs" : "Windows Update";
        F<Image>("CrumbIcon").Source = upd ? Native.Icon("wucltux.dll", -1, 32) ?? small : small;
        w.Title = T("Crumb").Text = upd ? "Windows Update" : p == "installed" ? "Installed Programs" : "Get Programs";
        if (upd) { if (p == "updatehistory") UpdHistory(); else if (p.StartsWith("updateinstall:")) UpdInstall(p.Substring(14).Split(',')); else UpdCheck(); return; }

        bool inst = p == "installed";
        Show(B("BInstall"), !inst); Show(B("BUninstall"), inst); Show(B("BUpdate"), true);
        items.Clear(); T("Empty").Text = ""; Buttons(); Summary("", "");
        if (!Winget.Present) { T("Empty").Text = "App Installer (winget) is not installed on this computer, so programs can't be listed."; return; }
        if (p == "get")
        {
            T("Heading").Text = "Install a program from the Internet"; T("Sub").Text = "To install a program, select it from the list and then click Install. To find more programs, use the search box.";
            for (int i = 0; i < Popular.GetLength(0); i++) Add(new Prog { Name = Popular[i, 0], Id = Popular[i, 1], Version = "", Source = "winget" });
            Summary("Popular programs", items.Count + " programs"); return;
        }
        if (inst)
        {
            T("Heading").Text = "Uninstall or update a program"; T("Sub").Text = "To uninstall or update a program, select it from the list and then click Uninstall or Update.";
            Busy("Looking for installed programs..."); bool ok = await LoadInstalled(); if (me != turn) return; Done();
            foreach (var x in installed.Values.OrderBy(x => x.Name, StringComparer.CurrentCultureIgnoreCase)) Add(x);
            if (!ok) T("Empty").Text = "The list of installed programs couldn't be read.";
            Summary("Installed programs", items.Count + " programs, " + items.Count(x => x.Available != "") + " updates available"); return;
        }
        bool store = p.StartsWith("store:"); string q = p.Substring(p.IndexOf(':') + 1), srcName = store ? "msstore" : "winget";
        F<TextBox>("Search").Text = q;
        T("Heading").Text = store ? "Search results in the Microsoft Store" : "Search results"; T("Sub").Text = "To install a program, select it from the list and then click Install.";
        if (store && !StoreTerms()) { T("Empty").Text = "To search the Microsoft Store, you need to accept its terms."; return; }
        Busy("Searching for \"" + q + "\"...");
        var r = await Winget.Run("search --query " + Winget.Quote(q) + " --source " + srcName + (store ? " --accept-source-agreements" : ""));
        if (me != turn) return; Done();
        foreach (var x in Winget.Table(r.Item2, srcName)) Add(x);
        if (items.Count == 0) T("Empty").Text = r.Item1 == 0 || r.Item1 == unchecked((int)0x8A150014) ? "No programs match your search." : "The search didn't work. Check your Internet connection and try again. (" + r.Item1.ToString("X8") + ")";
        Summary("Search results", items.Count + (items.Count == 1 ? " program" : " programs"));
    }

    void Add(Prog p) { p.Icon = small; Mark(p); items.Add(p); }
    void Mark(Prog p)
    {
        Prog i; if (!installed.TryGetValue(p.Id, out i)) { p.Status = ""; return; }
        p.Status = i.Available != "" ? "Update available: " + i.Available : "Installed";
        if (p.Version == "") p.Version = i.Version;
    }

    Task<bool> loading;
    Task<bool> LoadInstalled() { return loading ?? (loading = LoadCore()); }
    async Task<bool> LoadCore()
    {
        try
        {
            if (!Winget.Present) return false;
            var r = await Winget.Run("list --source winget");
            if (r.Item1 != 0) return false;
            var d = new Dictionary<string, Prog>(StringComparer.OrdinalIgnoreCase);
            foreach (var p in Winget.Table(r.Item2, "winget")) d[p.Id] = p;
            installed = d; foreach (var p in items) Mark(p); Buttons(); return true;
        }
        finally { loading = null; }
    }

    // The Store source has its own terms and sends the region; nothing is accepted before the user agrees here.
    bool StoreTerms()
    {
        using (var k = Registry.CurrentUser.CreateSubKey(Key))
        {
            if ((k.GetValue("StoreTerms") as int?) == 1) return true;
            var a = MessageBox.Show(w, "The Microsoft Store source has its own terms of transaction:\nhttps://aka.ms/microsoft-store-terms-of-transaction\n\nIt also needs your computer's two-letter region to work properly (for example \"US\").\n\nDo you accept these terms?", "Get Programs", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (a != MessageBoxResult.Yes) return false;
            k.SetValue("StoreTerms", 1, RegistryValueKind.DWord); return true;
        }
    }

    // winget doesn't list programs that came from the Microsoft Store, and their ordinary installers refuse to run next to them.
    static bool FromStore(string name)
    {
        using (var k = Registry.CurrentUser.OpenSubKey(@"Software\Classes\Local Settings\Software\Microsoft\Windows\CurrentVersion\AppModel\Repository\Packages"))
            return k != null && k.GetSubKeyNames().Any(n => { using (var s = k.OpenSubKey(n)) return s != null && Same(Native.Text(s.GetValue("DisplayName") as string), name); });
    }
    static bool Same(string store, string name) { return store != null && (store.Equals(name, StringComparison.OrdinalIgnoreCase) || store.StartsWith(name + " - ", StringComparison.OrdinalIgnoreCase)); }
    // The installer's own last message, when winget only names its log file.
    static string Reason(string all, string last)
    {
        try
        {
            var m = Regex.Match(all, @"[A-Za-z]:\\[^\r\n]+?\.log"); if (!m.Success || !File.Exists(m.Value) || new FileInfo(m.Value).Length > 4000000) return last;
            string line = File.ReadAllLines(m.Value).LastOrDefault(l => Regex.IsMatch(l, @"^\S+ E \[")); if (line == null) return last;
            line = line.Substring(line.IndexOf(']') + 1).Trim(); return line.Length < 5 || line.Length > 400 ? last : line;
        }
        catch (Exception) { return last; }
    }

    Prog Sel { get { return F<ListView>("List").SelectedItem as Prog; } }
    void Buttons()
    {
        var p = Sel; bool has = p != null && installed.ContainsKey(p.Id);
        B("BInstall").IsEnabled = p != null && !has && !working; B("BUninstall").IsEnabled = p != null && !working;
        B("BUpdate").IsEnabled = p != null && has && installed[p.Id].Available != "" && !working; Show(B("DUpdate"), B("BUpdate").IsEnabled); web = null; B("BWeb").IsEnabled = false;
    }
    void Summary(string a, string b) { if (Sel == null) { T("DName").Text = a; T("DInfo").Text = b; T("DText").Text = ""; } }
    void Busy(string s) { T("DName").Text = s; T("DInfo").Text = T("DText").Text = ""; Show(F<UIElement>("Busy"), true); }
    void Done() { Show(F<UIElement>("Busy"), working); }

    static string Field(string text, string name) { var m = Regex.Match(text, @"(?m)^\s*" + Regex.Escape(name) + @": (.+?)\r?$"); return m.Success ? m.Groups[1].Value.Trim() : ""; }
    async Task<string> Info(Prog p) { return (await Winget.Run("show --id " + p.Id + " -e --source " + p.Source + (p.Source == "msstore" ? " --accept-source-agreements" : ""))).Item2; }
    async void Details()
    {
        var p = Sel; if (p == null || working) return;
        T("DName").Text = p.Name; T("DInfo").Text = "Loading details..."; T("DText").Text = "";
        string t = await Info(p); if (Sel != p || working) return;
        var bits = new[] { Field(t, "Publisher"), Field(t, "Version") == "" ? "" : "Version " + Field(t, "Version"), Field(t, "License") }.Where(s => s != "");
        T("DInfo").Text = string.Join("   |   ", bits);
        var m = Regex.Match(t, @"(?ms)^Description:(.*?)(?=^\S)");
        T("DText").Text = Regex.Replace(m.Groups[1].Value, @"\s+", " ").Trim();
        string h = Field(t, "Homepage"); if (h == "") h = Field(t, "Publisher Url");
        Uri u; web = Uri.TryCreate(h, UriKind.Absolute, out u) && (u.Scheme == "https" || u.Scheme == "http") ? u.AbsoluteUri : null; B("BWeb").IsEnabled = web != null;
    }

    async void Change(string verb)
    {
        var p = Sel; if (p == null || working) return;
        string extra = "", ask, title = verb == "install" ? "Install a program" : verb == "upgrade" ? "Update a program" : "Uninstall a program";
        working = true; Buttons();
        try
        {
            if (verb == "uninstall") ask = "Are you sure you want to uninstall " + p.Name + " from your computer?";
            else
            {
                Busy("Getting information about " + p.Name + "...");
                if (verb == "install")
                {
                    await LoadInstalled(); Prog had; // the list may still be loading when Install is clicked
                    if (installed.TryGetValue(p.Id, out had)) { MessageBox.Show(w, p.Name + " is already installed on this computer." + (had.Available == "" ? "" : "\n\nTo get version " + had.Available + ", click Update."), title, MessageBoxButton.OK, MessageBoxImage.Information); return; }
                    if (p.Source == "winget" && FromStore(p.Name)) { MessageBox.Show(w, p.Name + " is already installed on this computer from the Microsoft Store.\n\nTo install this version instead, uninstall that one first.", title, MessageBoxButton.OK, MessageBoxImage.Information); return; }
                }
                string t = await Info(p);
                string lic = Field(t, "License"), licUrl = Field(t, "License Url"), from = Field(t, "Installer Url"); Uri u;
                ask = "Do you want to " + (verb == "install" ? "install " : "update ") + p.Name + "?\n\nPublisher: " + Field(t, "Publisher") + "\nVersion: " + Field(t, "Version") + (Uri.TryCreate(from, UriKind.Absolute, out u) ? "\nDownloaded from: " + u.Host : "")
                    + "\nLicense: " + (lic == "" ? "not stated" : lic) + (licUrl == "" ? "" : "\n" + licUrl) + "\n\nBy clicking Yes, you accept the license terms of this program.";
                extra = " --accept-package-agreements";
            }
            if (MessageBox.Show(w, ask, title, MessageBoxButton.YesNo, verb == "uninstall" ? MessageBoxImage.Warning : MessageBoxImage.Question) != MessageBoxResult.Yes) return;
            if (p.Source == "msstore") extra += " --accept-source-agreements";
            Busy((verb == "install" ? "Installing " : verb == "upgrade" ? "Updating " : "Uninstalling ") + p.Name + "..."); T("DText").Text = "Windows might ask for your permission.";
            string last = "";
            var r = await Winget.Run(verb + " --id " + p.Id + " -e --source " + p.Source + extra, s => { last = s; w.Dispatcher.BeginInvoke((Action)(() => T("DInfo").Text = s)); });
            if (r.Item1 == 0) MessageBox.Show(w, p.Name + (verb == "uninstall" ? " was removed." : verb == "install" ? " was installed." : " was updated."), title, MessageBoxButton.OK, MessageBoxImage.Information);
            else if (r.Item1 == unchecked((int)0x8A15002B)) MessageBox.Show(w, p.Name + " is already installed and up to date.", title, MessageBoxButton.OK, MessageBoxImage.Information);
            else MessageBox.Show(w, p.Name + " couldn't be " + (verb == "uninstall" ? "removed" : verb == "install" ? "installed" : "updated") + ".\n\n" + Reason(r.Item2, last) + "\n\nError code: " + r.Item1.ToString("X8"), title, MessageBoxButton.OK, MessageBoxImage.Error);
        }
        catch (Exception e) { MessageBox.Show(w, e.Message, title, MessageBoxButton.OK, MessageBoxImage.Error); }
        finally { working = false; Done(); }
        await LoadInstalled(); if (page == "installed") Open(page, false); else { Buttons(); Details(); }
    }

    // ---- Windows Update ----
    static Task<X> Sta<X>(Func<X> f)
    {
        var t = new TaskCompletionSource<X>();
        var th = new Thread(() => { try { t.SetResult(f()); } catch (Exception e) { t.SetException(e); } }) { IsBackground = true };
        th.SetApartmentState(ApartmentState.STA); th.Start(); return t.Task;
    }
    static dynamic Com(string id) { return Activator.CreateInstance(Type.GetTypeFromProgID(id)); }
    public static bool Admin { get { return new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator); } }

    void Box(string kind, string title, string text, string button, Action a, bool? busy = null)
    {
        F<Border>("UStripe").Background = new SolidColorBrush((Color)ColorConverter.ConvertFromString(kind == "red" ? "#C80000" : kind == "yellow" ? "#F2B100" : kind == "green" ? "#1E8E1E" : "#4A86C5"));
        Show(F<Border>("UStripe"), kind != "blue");
        F<Image>("UIcon").Source = kind == "blue" ? Native.Icon("wucltux.dll", -1, 96) ?? big : Native.Icon("imageres.dll", kind == "red" ? -105 : kind == "yellow" ? -107 : -106, 96);
        T("UTitle").Text = title; T("UText").Text = text; Show(T("UText"), text != "");
        B("UAction").Content = button; Show(B("UAction"), button != null); uAction = a;
        var pb = F<ProgressBar>("UBusy"); Show(pb, busy != null); pb.IsIndeterminate = busy == true; B("UCheck").IsEnabled = busy == null;
    }

    void Columns(bool check, params object[] c)
    {
        var g = (GridView)F<ListView>("UList").View; g.Columns.Clear();
        if (check)
        {
            var f = new FrameworkElementFactory(typeof(CheckBox)); f.SetBinding(CheckBox.IsCheckedProperty, new Binding("On") { Mode = BindingMode.TwoWay }); f.SetBinding(System.Windows.Automation.AutomationProperties.NameProperty, new Binding("Title"));
            g.Columns.Add(new GridViewColumn { Width = 30, CellTemplate = new DataTemplate { VisualTree = f } });
        }
        for (int i = 0; i < c.Length; i += 3) g.Columns.Add(new GridViewColumn { Header = c[i], DisplayMemberBinding = new Binding((string)c[i + 1]), Width = Convert.ToDouble(c[i + 2]) });
    }

    static string When(object o) { try { var d = DateTime.SpecifyKind(Convert.ToDateTime(o), DateTimeKind.Utc).ToLocalTime(); return d.Year < 2001 ? "Never" : (d.Date == DateTime.Today ? "Today at " : d.ToShortDateString() + " at ") + d.ToShortTimeString(); } catch { return "Never"; } }
    async void Facts()
    {
        try { T("UFacts").Text = await Sta(() => { dynamic r = Com("Microsoft.Update.AutoUpdate").Results; return When(r.LastSearchSuccessDate) + "\n" + When(r.LastInstallationSuccessDate) + (MicrosoftUpdate() ? "\nFor Windows and other products from Microsoft Update" : "\nFor Windows only"); }); } catch { T("UFacts").Text = ""; }
    }

    static bool MicrosoftUpdate()
    {
        dynamic l = Com("Microsoft.Update.ServiceManager").Services;
        for (int i = 0; i < (int)l.Count; i++)
            if (((string)l.Item(i).ServiceID).Equals("7971f918-a847-4430-9279-4a52d1efe18d", StringComparison.OrdinalIgnoreCase) && (bool)l.Item(i).IsRegisteredWithAU) return true;
        return false;
    }

    static List<Upd> Search()
    {
        dynamic found = Com("Microsoft.Update.Session").CreateUpdateSearcher().Search("IsInstalled=0 and IsHidden=0"); var res = new List<Upd>();
        for (int i = 0; i < (int)found.Updates.Count; i++)
        {
            dynamic u = found.Updates.Item(i); double mb = Convert.ToDouble(u.MaxDownloadSize) / 1048576; bool auto = (bool)u.AutoSelectOnWebSites;
            res.Add(new Upd { On = auto, Title = (string)u.Title, Kind = (int)u.Type == 2 ? "Driver" : auto ? "Important" : "Optional", Size = mb >= 1 ? Math.Round(mb) + " MB" : "Less than 1 MB", Id = (string)u.Identity.UpdateID });
        }
        return res.OrderByDescending(x => x.On).ThenBy(x => x.Title).ToList();
    }

    async void UpdCheck()
    {
        int me = turn; Facts(); T("UHeading").Text = "Windows Update"; Show(F<UIElement>("UBox"), true); Show(F<UIElement>("UList"), false);
        Box("blue", "Checking for updates...", "", null, null, true);
        List<Upd> l; try { l = await Sta<List<Upd>>(Search); } catch (Exception e) { if (me == turn) Box("red", "Windows could not search for new updates", "Error: " + e.HResult.ToString("X8") + "  " + e.Message, "Try again", UpdCheck); return; }
        if (me != turn) return; Facts();
        if (l.Count == 0) { Box("green", "Windows is up to date", "There are no updates available for your computer.", null, null); return; }
        int n = l.Count(x => x.On); Columns(true, "Name", "Title", 440, "Type", "Kind", 80, "Size", "Size", 110);
        F<ListView>("UList").ItemsSource = l; Show(F<UIElement>("UList"), true);
        Box(n > 0 ? "yellow" : "green", n == 0 ? "No important updates available" : n == 1 ? "1 important update is available" : n + " important updates are available", "Select the updates you want to install, and then click Install updates.", "Install updates", () =>
        {
            var ids = l.Where(x => x.On).Select(x => x.Id).ToArray();
            if (ids.Length == 0) { MessageBox.Show(w, "Select at least one update.", w.Title, MessageBoxButton.OK, MessageBoxImage.Information); return; }
            if (Admin && host == IntPtr.Zero) { Go("updateinstall:" + string.Join(",", ids)); return; }
            try { Process.Start(new ProcessStartInfo(Assembly.GetExecutingAssembly().Location, "/updateinstall " + string.Join(",", ids)) { UseShellExecute = true, Verb = "runas" }); if (host == IntPtr.Zero) w.Close(); } catch (Win32Exception) { }
        });
    }

    async void UpdInstall(string[] ids)
    {
        T("UHeading").Text = "Windows Update"; Facts(); Show(F<UIElement>("UBox"), true); Show(F<UIElement>("UList"), false);
        if (!Admin || ids.Any(i => !Regex.IsMatch(i, @"^[0-9A-Fa-f\-]{36}$"))) { Open("update", false); return; }
        working = true; Box("blue", "Preparing to install updates...", "", null, null, true);
        Action<string, string> say = (a, b) => w.Dispatcher.BeginInvoke((Action)(() => Box("blue", a, b, null, null, true)));
        Func<string, bool> eula = s => (bool)w.Dispatcher.Invoke((Func<bool>)(() => MessageBox.Show(w, s.Length > 3000 ? s.Substring(0, 3000) + "..." : s, "Do you accept the license terms?", MessageBoxButton.YesNo, MessageBoxImage.Question) == MessageBoxResult.Yes));
        try
        {
            var r = await Sta(() =>
            {
                dynamic s = Com("Microsoft.Update.Session"), found = s.CreateUpdateSearcher().Search("IsInstalled=0 and IsHidden=0"); var pickd = new List<object>();
                for (int i = 0; i < (int)found.Updates.Count; i++)
                {
                    dynamic u = found.Updates.Item(i); if (!ids.Contains((string)u.Identity.UpdateID, StringComparer.OrdinalIgnoreCase)) continue;
                    if (!(bool)u.EulaAccepted) { if (!eula((string)u.Title + "\n\n" + (string)u.EulaText)) continue; u.AcceptEula(); }
                    pickd.Add(u);
                }
                int ok = 0, n = 0; bool reboot = false; var bad = new List<string>();
                foreach (dynamic u in pickd)
                {
                    n++; string title = (string)u.Title, head = "Update " + n + " of " + pickd.Count; int code = 0;
                    try
                    {
                        dynamic c = Com("Microsoft.Update.UpdateColl"); c.Add(u);
                        if (!(bool)u.IsDownloaded) { say("Downloading updates...", head + ": " + title); dynamic d = s.CreateUpdateDownloader(); d.Updates = c; d.Download(); }
                        say("Installing updates...", head + ": " + title); dynamic ins = s.CreateUpdateInstaller(); ins.Updates = c; dynamic res = ins.Install();
                        reboot |= (bool)res.RebootRequired; if ((int)res.ResultCode == 2) { ok++; continue; } code = (int)res.GetUpdateResult(0).HResult;
                    }
                    catch (Exception e) { code = e.HResult; }
                    bad.Add(title + " (error " + code.ToString("X8") + ")");
                }
                return Tuple.Create(ok, reboot, bad);
            });
            Facts(); string fail = r.Item3.Count == 0 ? "" : "\n\nNot installed:\n" + string.Join("\n", r.Item3);
            if (r.Item2) Box("yellow", "Restart your computer to finish installing updates", "Save your files and close all programs first." + fail, "Restart now", () => { if (MessageBox.Show(w, "Restart the computer now?", w.Title, MessageBoxButton.YesNo, MessageBoxImage.Question) == MessageBoxResult.Yes) Launch("shutdown.exe", "/r /t 5"); });
            else if (r.Item3.Count > 0) Box("red", "Some updates were not installed", r.Item1 + " installed." + fail, "Try again", () => Open("update", false));
            else Box("green", r.Item1 == 0 ? "No updates were installed" : "The updates were successfully installed", r.Item1 + (r.Item1 == 1 ? " update" : " updates") + " installed.", null, null);
        }
        catch (Exception e) { Box("red", "Windows could not install the updates", "Error: " + e.HResult.ToString("X8") + "  " + e.Message, "Try again", () => Open("update", false)); }
        finally { working = false; }
    }

    async void UpdHistory()
    {
        int me = turn; Facts(); T("UHeading").Text = "Review your update history"; Show(F<UIElement>("UBox"), false); B("UCheck").IsEnabled = true;
        Columns(false, "Name", "Title", 400, "Status", "Kind", 90, "Date Installed", "Size", 140); F<ListView>("UList").ItemsSource = null; Show(F<UIElement>("UList"), true);
        try
        {
            var l = await Sta(() =>
            {
                dynamic s = Com("Microsoft.Update.Session").CreateUpdateSearcher(); int n = Math.Min((int)s.GetTotalHistoryCount(), 200); var res = new List<Upd>(); if (n == 0) return res;
                dynamic h = s.QueryHistory(0, n);
                for (int i = 0; i < n; i++) { dynamic e = h.Item(i); int c = (int)e.ResultCode; if (string.IsNullOrEmpty((string)e.Title)) continue; res.Add(new Upd { Title = (string)e.Title, Kind = c == 2 || c == 3 ? "Successful" : c == 5 ? "Canceled" : "Failed", Size = When(e.Date) }); }
                return res;
            });
            if (me == turn) F<ListView>("UList").ItemsSource = l;
        }
        catch (Exception e) { if (me == turn) MessageBox.Show(w, e.Message, w.Title, MessageBoxButton.OK, MessageBoxImage.Error); }
    }
}

static class Program
{
    // ms-windows-store: links open here. Only the product ID or the search text is taken from the link.
    static string FromLink(string link)
    {
        if (link.IndexOf("downloadsandupdates", StringComparison.OrdinalIgnoreCase) >= 0) return "installed";
        var m = Regex.Match(link, @"[?&]ProductId=([A-Za-z0-9]{12,14})(?:&|$)", RegexOptions.IgnoreCase);
        if (!m.Success) m = Regex.Match(link, @"[?&]query=([^&]+)", RegexOptions.IgnoreCase);
        return m.Success ? "store:" + Uri.UnescapeDataString(m.Groups[1].Value.Replace('+', ' ')) : "get";
    }

    const string Pages = "::{26EE0668-A00A-44D7-9371-BEB064C98683}\\0\\::", Update = "{36eef7db-88ad-4e81-ad49-0e313f0c35f8}", Programs = "{6B0B2F0E-5F0C-4C57-9A3D-417E6D2C90B7}";
    // Opens the page in a Control Panel window when ShellPages.dll is registered.
    static bool InExplorer(string p)
    {
        if (p.StartsWith("updateinstall:")) return false;
        using (var k = Registry.ClassesRoot.OpenSubKey("CLSID\\" + Programs + "\\InProcServer32")) if (k == null) return false;
        try { dynamic sh = Activator.CreateInstance(Type.GetTypeFromProgID("Shell.Application")); sh.Open("shell:" + Pages + (p.StartsWith("update") ? Update : Programs) + (p == "get" || p == "update" ? "" : "\\" + p)); return true; } catch (Exception) { return false; }
    }

    // One process draws all the embedded pages; it ends ten minutes after the last one is closed.
    static readonly Dictionary<IntPtr, Shell> views = new Dictionary<IntPtr, Shell>(); static HwndSource server;
    static void View(string s)
    {
        int i = s.IndexOf('|'); long n; if (i < 1 || !long.TryParse(s.Substring(0, i), out n)) return;
        var h = (IntPtr)n; string p = s.Substring(i + 1); if (Native.ClassOf(h) != "Win7ProgramsView" || !Regex.IsMatch(p, @"^(get|installed|update|updatehistory|(find|store):[^\p{Cc}]{0,300})$")) return;
        foreach (var x in views.Where(x => x.Value.Gone && !x.Value.Working).Select(x => x.Key).ToList()) views.Remove(x);
        Shell old; if (views.TryGetValue(h, out old) && !old.Gone) old.Reopen(p); else views[h] = new Shell(p, false, h);
    }
    static void Serve(Application app, string first)
    {
        app.ShutdownMode = ShutdownMode.OnExplicitShutdown;
        server = new HwndSource(new HwndSourceParameters(Shell.Admin ? "Win7ProgramsServer admin" : "Win7ProgramsServer", 0, 0) { ParentWindow = (IntPtr)(-3), WindowStyle = 0 });
        server.AddHook((IntPtr h, int m, IntPtr a, IntPtr b, ref bool done) =>
        {
            if (m != 0x4A) return IntPtr.Zero; done = true; var c = (Native.CopyData)Marshal.PtrToStructure(b, typeof(Native.CopyData));
            if (c.What != (IntPtr)1 || c.Size < 4 || c.Size > 2000 || (c.Size & 1) != 0) return IntPtr.Zero;
            string s = Marshal.PtrToStringUni(c.Data, c.Size / 2 - 1); app.Dispatcher.BeginInvoke((Action)(() => View(s))); return (IntPtr)1;
        });
        int idle = 0; var t = new DispatcherTimer { Interval = TimeSpan.FromMinutes(1) };
        t.Tick += delegate { idle = views.Values.Any(x => !x.Gone || x.Working) ? 0 : idle + 1; if (idle >= 10) app.Shutdown(); }; t.Start();
        app.Dispatcher.BeginInvoke((Action)(() => View(first)));
    }

    [STAThread]
    static void Main(string[] a)
    {
        string start = "get";
        if (a.Length > 0)
        {
            if (a[0] == "/update") start = "update";
            else if (a[0] == "/installed") start = "installed";
            else if (a[0] == "/search" && a.Length > 1) start = "find:" + a[1];
            else if (a[0] == "/updateinstall" && a.Length > 1) start = "updateinstall:" + a[1];
            else if (a[0].StartsWith("ms-windows-store:", StringComparison.OrdinalIgnoreCase)) start = FromLink(a[0]);
        }
        string embed = null; if (a.Length == 2 && a[0] == "/host" && Regex.IsMatch(a[1], "^([0-9a-f]{4}){3,1000}$")) embed = new string(Enumerable.Range(0, a[1].Length / 4).Select(i => (char)Convert.ToInt32(a[1].Substring(i * 4, 4), 16)).ToArray());
        if (embed == null && !a.Contains("/window") && InExplorer(start)) return;
        var app = new Application();
        try { app.Resources.MergedDictionaries.Add(new ResourceDictionary { Source = new Uri("/PresentationFramework.Aero, Version=4.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35;component/themes/aero.normalcolor.xaml", UriKind.Relative) }); } catch { }
        app.DispatcherUnhandledException += (s, e) => { MessageBox.Show(e.Exception.Message, "Get Programs", MessageBoxButton.OK, MessageBoxImage.Error); e.Handled = true; };
        if (embed != null) { Serve(app, embed); app.Run(); return; }
        app.Run(new Shell(start, a.Contains("/replace")).Window);
    }
}
