using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Interop;
using System.Windows.Media;

// Windows 7 style "Biometric Devices": records fingers and ties them to the account's password through the Windows Biometric Framework.
// The password is typed into Windows' own prompt; the packed result goes straight to the biometric service and is wiped here.
static class Bio
{
    [StructLayout(LayoutKind.Sequential)] public struct Identity { public uint Type, Size; [MarshalAs(UnmanagedType.ByValArray, SizeConst = 68)] public byte[] Data; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct UiInfo { public int cb; public IntPtr parent; public string message, caption; public IntPtr banner; }
    [DllImport("winbio.dll")] public static extern int WinBioEnumBiometricUnits(uint factor, out IntPtr units, out IntPtr count);
    [DllImport("winbio.dll")] public static extern int WinBioOpenSession(uint factor, IntPtr pool, uint flags, IntPtr units, IntPtr n, IntPtr db, out uint session);
    [DllImport("winbio.dll")] public static extern int WinBioCloseSession(uint s);
    [DllImport("winbio.dll")] public static extern int WinBioCancel(uint s);
    [DllImport("winbio.dll")] public static extern int WinBioFree(IntPtr p);
    [DllImport("winbio.dll")] public static extern int WinBioEnrollBegin(uint s, byte finger, uint unit);
    [DllImport("winbio.dll")] public static extern int WinBioEnrollCapture(uint s, out uint reject);
    [DllImport("winbio.dll")] public static extern int WinBioEnrollCommit(uint s, out Identity id, out byte isNew);
    [DllImport("winbio.dll")] public static extern int WinBioEnrollDiscard(uint s);
    [DllImport("winbio.dll")] public static extern int WinBioEnumEnrollments(uint s, uint unit, ref Identity id, out IntPtr fingers, out IntPtr count);
    [DllImport("winbio.dll")] public static extern int WinBioDeleteTemplate(uint s, uint unit, ref Identity id, byte finger);
    [DllImport("winbio.dll")] public static extern int WinBioIdentify(uint s, out uint unit, out Identity id, out byte finger, out uint reject);
    [DllImport("winbio.dll")] public static extern int WinBioSetCredential(int type, IntPtr data, IntPtr size, int format);
    [DllImport("winbio.dll")] public static extern int WinBioRemoveCredential(Identity id, int type);
    [DllImport("winbio.dll")] public static extern int WinBioGetCredentialState(Identity id, int type, out int state);
    [DllImport("credui.dll", CharSet = CharSet.Unicode)] public static extern int CredUIPromptForWindowsCredentialsW(ref UiInfo ui, int error, ref uint package, IntPtr inBuf, uint inSize, out IntPtr outBuf, out uint outSize, ref bool save, uint flags);
    [DllImport("ole32.dll")] public static extern void CoTaskMemFree(IntPtr p);

    public static Identity Me() { var sid = WindowsIdentity.GetCurrent().User; var i = new Identity { Type = 3, Size = (uint)sid.BinaryLength, Data = new byte[68] }; sid.GetBinaryForm(i.Data, 0); return i; }
    public static uint Unit() { IntPtr p, n; if (WinBioEnumBiometricUnits(8, out p, out n) != 0 || n == IntPtr.Zero) return 0; uint u = (uint)Marshal.ReadInt32(p); WinBioFree(p); return u; }
    public static int Open(out uint s) { return WinBioOpenSession(8, (IntPtr)1, 0, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, out s); }
    public static List<byte> Fingers()
    {
        var r = new List<byte>(); uint s; if (Open(out s) != 0) return r; IntPtr p, n; var me = Me();
        if (WinBioEnumEnrollments(s, Unit(), ref me, out p, out n) == 0) { for (int i = 0; i < (int)n; i++) r.Add(Marshal.ReadByte(p, i)); WinBioFree(p); }
        WinBioCloseSession(s); return r;
    }
    public static int State() { int st; return WinBioGetCredentialState(Me(), 1, out st) == 0 ? st : 0; } // 1 not set, 2 set, 3 no longer valid
    public static string Hex(int hr) { return "0x" + hr.ToString("X8"); }
}

class App
{
    static readonly string[] Names = { "", "Right thumb", "Right index finger", "Right middle finger", "Right ring finger", "Right little finger", "Left thumb", "Left index finger", "Left middle finger", "Left ring finger", "Left little finger" };
    readonly Window w = new Window { Title = "Biometric Devices", Width = 560, Height = 430, ResizeMode = ResizeMode.CanMinimize, Background = Brushes.White, FontFamily = new FontFamily("Segoe UI"), FontSize = 12, WindowStartupLocation = WindowStartupLocation.CenterScreen, UseLayoutRounding = true };
    readonly ComboBox finger = new ComboBox { Width = 180, HorizontalAlignment = HorizontalAlignment.Left };
    readonly TextBlock enrolled = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 10) }, password = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 8) }, status = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(24, 0, 24, 0), MinHeight = 34, VerticalAlignment = VerticalAlignment.Center };
    readonly List<Button> buttons = new List<Button>(); Button cancel; uint session; volatile bool stop;

    static TextBlock Head(string t) { return new TextBlock { Text = t, Foreground = new SolidColorBrush(Color.FromRgb(0, 51, 153)), FontSize = 16, Margin = new Thickness(0, 0, 0, 8), TextWrapping = TextWrapping.Wrap }; }
    static TextBlock Sub(string t) { return new TextBlock { Text = t, Foreground = new SolidColorBrush(Color.FromRgb(0, 51, 153)), Margin = new Thickness(0, 14, 0, 6) }; }
    Button Btn(string t, Action a) { var b = new Button { Content = t, MinWidth = 86, Height = 23, Padding = new Thickness(8, 0, 8, 0), Margin = new Thickness(0, 0, 8, 0) }; b.Click += (s, e) => a(); buttons.Add(b); return b; }
    static StackPanel Row(params UIElement[] x) { var p = new StackPanel { Orientation = Orientation.Horizontal }; foreach (var i in x) p.Children.Add(i); return p; }

    App()
    {
        for (byte i = 1; i <= 10; i++) finger.Items.Add(new ComboBoxItem { Content = Names[i], Tag = i }); finger.SelectedIndex = 1; finger.Margin = new Thickness(0, 0, 8, 0);
        var p = new StackPanel { Margin = new Thickness(24, 18, 24, 0) };
        p.Children.Add(Head("Use your fingerprint to log on to Windows"));
        p.Children.Add(new TextBlock { Text = "First record a finger, then save your Windows password. Windows uses the password when it recognizes the finger.", TextWrapping = TextWrapping.Wrap });
        p.Children.Add(Sub("1. Fingerprints")); p.Children.Add(enrolled);
        p.Children.Add(Row(finger, Btn("_Record", Record), Btn("_Delete", Delete), Btn("_Test", Test)));
        p.Children.Add(Sub("2. Windows password")); p.Children.Add(password);
        p.Children.Add(Row(Btn("_Save password...", SavePassword), Btn("Re_move", RemovePassword)));
        cancel = Btn("Cancel", Stop); buttons.Remove(cancel); cancel.IsEnabled = false; cancel.Margin = new Thickness(0, 0, 24, 0);
        var bar = new DockPanel { Height = 58, Background = new SolidColorBrush(Color.FromRgb(240, 240, 240)) }; DockPanel.SetDock(cancel, Dock.Right); bar.Children.Add(cancel); bar.Children.Add(status);
        var root = new DockPanel(); DockPanel.SetDock(bar, Dock.Bottom); root.Children.Add(bar); root.Children.Add(p); w.Content = root;
        w.Closing += (s, e) => Stop(); Refresh();
    }
    void Refresh()
    {
        if (Bio.Unit() == 0) { status.Text = "No fingerprint reader was found."; foreach (var b in buttons) b.IsEnabled = false; }
        var f = Bio.Fingers(); var t = new List<string>(); foreach (var i in f) t.Add(i < Names.Length ? Names[i] : "finger " + i);
        enrolled.Text = f.Count == 0 ? "No fingerprints have been recorded." : "Recorded: " + string.Join(", ", t.ToArray());
        int st = Bio.State(); password.Text = st == 2 ? "Your password is saved with your fingerprint." : st == 3 ? "The saved password is no longer valid. Save the new one." : "No password is saved.";
    }
    byte Finger { get { return (byte)((ComboBoxItem)finger.SelectedItem).Tag; } }
    void Say(string t) { w.Dispatcher.BeginInvoke((Action)(() => status.Text = t)); }
    void Stop() { stop = true; if (session != 0) Bio.WinBioCancel(session); }

    // Runs the work with an open session away from the window, so that it stays responsive while the reader waits.
    void Work(string first, Func<uint, string> job)
    {
        foreach (var b in buttons) b.IsEnabled = false; cancel.IsEnabled = true; stop = false; status.Text = first;
        var th = new Thread(() =>
        {
            uint s; int hr = Bio.Open(out s); string r;
            if (hr != 0) r = "The fingerprint reader could not be opened (" + Bio.Hex(hr) + ").";
            else { session = s; r = job(s); session = 0; Bio.WinBioCloseSession(s); }
            w.Dispatcher.BeginInvoke((Action)(() => { foreach (var b in buttons) b.IsEnabled = true; cancel.IsEnabled = false; Refresh(); status.Text = r; }));
        }); th.IsBackground = true; th.Start();
    }
    void Record()
    {
        byte f = Finger; uint unit = Bio.Unit();
        Work("Place your " + Names[f].ToLower() + " on the reader.", s =>
        {
            int hr = Bio.WinBioEnrollBegin(s, f, unit); if (hr != 0) return "Recording could not start (" + Bio.Hex(hr) + ").";
            for (int good = 0; ; )
            {
                uint why; hr = Bio.WinBioEnrollCapture(s, out why);
                if (stop) { Bio.WinBioEnrollDiscard(s); return "Cancelled."; }
                if (hr == 0) break;
                if (hr == 0x00090001) { good++; Say("Good (" + good + "). Lift the finger and place it again, slightly shifted."); }
                else if (hr == unchecked((int)0x80098008)) Say("That did not read well. Place the finger again.");
                else { Bio.WinBioEnrollDiscard(s); return "Recording failed (" + Bio.Hex(hr) + ")."; }
            }
            Bio.Identity id; byte isNew; hr = Bio.WinBioEnrollCommit(s, out id, out isNew);
            return hr == 0 ? "The fingerprint is recorded. Now save your password." : hr == unchecked((int)0x8009801C) ? "This fingerprint is already recorded." : "The fingerprint could not be saved (" + Bio.Hex(hr) + ").";
        });
    }
    void Delete()
    {
        byte f = Finger; if (!Bio.Fingers().Contains(f)) { status.Text = Names[f] + " is not recorded."; return; }
        if (MessageBox.Show(w, "Delete the recorded fingerprint: " + Names[f].ToLower() + "?", w.Title, MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes) return;
        uint unit = Bio.Unit(); Work("Deleting...", s => { var me = Bio.Me(); int hr = Bio.WinBioDeleteTemplate(s, unit, ref me, f); return hr == 0 ? "Deleted." : "Could not delete (" + Bio.Hex(hr) + ")."; });
    }
    void Test()
    {
        Work("Place a recorded finger on the reader.", s =>
        {
            uint u, why; Bio.Identity id; byte f; int hr = Bio.WinBioIdentify(s, out u, out id, out f, out why);
            if (stop) return "Cancelled."; return hr == 0 ? "Recognized: " + (f < Names.Length ? Names[f] : "finger " + f) + "." : hr == unchecked((int)0x80098008) ? "That did not read well. Try again." : "Not recognized (" + Bio.Hex(hr) + ").";
        });
    }
    void SavePassword()
    {
        var ui = new Bio.UiInfo { parent = new WindowInteropHelper(w).Handle, caption = "Biometric Devices", message = "Type your Windows password to use it with your fingerprint." }; ui.cb = Marshal.SizeOf(ui);
        uint pkg = 0, size; IntPtr buf; bool save = false; int e = Bio.CredUIPromptForWindowsCredentialsW(ref ui, 0, ref pkg, IntPtr.Zero, 0, out buf, out size, ref save, 0x200);
        if (e != 0) { status.Text = e == 1223 ? "Cancelled." : "The password prompt failed (" + e + ")."; return; }
        int hr; try { hr = Bio.WinBioSetCredential(1, buf, (IntPtr)(int)size, 2); } finally { for (int i = 0; i < size; i++) Marshal.WriteByte(buf, i, 0); Bio.CoTaskMemFree(buf); }
        Refresh(); status.Text = hr == 0 ? "The password is saved. Lock the computer (Win+L) and try your finger." : "Windows did not accept it (" + Bio.Hex(hr) + ").";
    }
    void RemovePassword() { int hr = Bio.WinBioRemoveCredential(Bio.Me(), 1); Refresh(); status.Text = hr == 0 ? "The saved password is removed." : "Nothing was removed (" + Bio.Hex(hr) + ")."; }

    static string Check() // what can be tried without a finger
    {
        uint s, u = Bio.Unit(); int hr = Bio.Open(out s); var r = "unit " + u + " open " + Bio.Hex(hr); hr = Bio.WinBioEnrollBegin(s, 2, u); r += " enroll " + Bio.Hex(hr); if (hr == 0) r += " discard " + Bio.Hex(Bio.WinBioEnrollDiscard(s));
        Bio.WinBioCloseSession(s); return r + " fingers " + Bio.Fingers().Count + " password state " + Bio.State();
    }
    [STAThread] static void Main(string[] a)
    {
        if (a.Length == 2 && a[0] == "/check") { File.WriteAllText(a[1], Check()); return; }
        var app = new Application();
        try { app.Resources.MergedDictionaries.Add(new ResourceDictionary { Source = new Uri("/PresentationFramework.Aero, Version=4.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35;component/themes/aero.normalcolor.xaml", UriKind.Relative) }); } catch { }
        app.DispatcherUnhandledException += (s, e) => { MessageBox.Show(e.Exception.Message, "Biometric Devices", MessageBoxButton.OK, MessageBoxImage.Error); e.Handled = true; };
        app.Run(new App().w);
    }
}
