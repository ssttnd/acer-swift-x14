// Shows Windows 10 toast notifications as Windows 7 tray balloons.
// With the Windows 7 explorer.exe the toasts have no host and never appear, but the notification
// platform still stores each one in %LOCALAPPDATA%\Microsoft\Windows\Notifications\wpndatabase.db.
// This polls that database (read-only, through the system's winsqlite3.dll) and shows every new
// toast as a balloon from a temporary tray icon with the sending app's icon. Clicking the balloon
// opens the app.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using System.Xml;

static class ToastBalloons
{
    // ---------------- sqlite ----------------
    const int SQLITE_OPEN_READONLY = 1, SQLITE_ROW = 100;
    [DllImport("winsqlite3.dll")] static extern int sqlite3_open_v2(byte[] f, out IntPtr db, int flags, IntPtr vfs);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_prepare_v2(IntPtr db, byte[] sql, int n, out IntPtr st, IntPtr tail);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_bind_int64(IntPtr st, int i, long v);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_step(IntPtr st);
    [DllImport("winsqlite3.dll")] static extern long sqlite3_column_int64(IntPtr st, int i);
    [DllImport("winsqlite3.dll")] static extern IntPtr sqlite3_column_blob(IntPtr st, int i);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_column_bytes(IntPtr st, int i);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_finalize(IntPtr st);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_close(IntPtr db);
    [DllImport("winsqlite3.dll")] static extern int sqlite3_busy_timeout(IntPtr db, int ms);

    static string Col(IntPtr st, int i)
    {
        int n = sqlite3_column_bytes(st, i);
        if (n <= 0) return "";
        var b = new byte[n];
        Marshal.Copy(sqlite3_column_blob(st, i), b, 0, n);
        return Encoding.UTF8.GetString(b);
    }

    class Toast { public long Order; public string App, Title, Body; }

    static readonly string Db = Environment.ExpandEnvironmentVariables(
        @"%LOCALAPPDATA%\Microsoft\Windows\Notifications\wpndatabase.db");

    // Returns toasts with [Order] > after; null if the database could not be read.
    static List<Toast> Read(long after)
    {
        IntPtr db, st;
        if (sqlite3_open_v2(Encoding.UTF8.GetBytes(Db + "\0"), out db, SQLITE_OPEN_READONLY, IntPtr.Zero) != 0) return null;
        var list = new List<Toast>();
        try
        {
            sqlite3_busy_timeout(db, 2000);
            const string sql = "select n.[Order], h.PrimaryId, n.Payload from Notification n " +
                               "join NotificationHandler h on h.RecordId = n.HandlerId " +
                               "where n.Type = 'toast' and n.[Order] > ?1 order by n.[Order]";
            if (sqlite3_prepare_v2(db, Encoding.UTF8.GetBytes(sql + "\0"), -1, out st, IntPtr.Zero) != 0) return null;
            sqlite3_bind_int64(st, 1, after);
            while (sqlite3_step(st) == SQLITE_ROW)
            {
                var t = new Toast { Order = sqlite3_column_int64(st, 0), App = Col(st, 1) };
                Parse(Col(st, 2), t);
                list.Add(t);
            }
            sqlite3_finalize(st);
        }
        finally { sqlite3_close(db); }
        return list;
    }

    static void Parse(string xml, Toast t)
    {
        var texts = new List<string>();
        try
        {
            var d = new XmlDocument();
            d.LoadXml(xml);
            foreach (XmlNode n in d.SelectNodes("//binding/text"))
            {
                // skip attribution / placement texts that are not part of the message
                var p = n.Attributes != null ? n.Attributes["placement"] : null;
                if (p != null && p.Value == "attribution") continue;
                string s = n.InnerText.Trim();
                if (s.Length > 0) texts.Add(s);
            }
        }
        catch { }
        t.Title = texts.Count > 0 ? texts[0] : "";
        t.Body = texts.Count > 1 ? string.Join("\n", texts.GetRange(1, texts.Count - 1)) : "";
    }

    // ---------------- app name, icon, activation ----------------
    [ComImport, Guid("2e941141-7f97-4756-ba1d-9decde894a3d"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IApplicationActivationManager { int ActivateApplication(string id, string args, int opt, out uint pid); }
    [ComImport, Guid("45BA127D-10A8-46EA-8AB7-56EA9078943C")] class ApplicationActivationManager { }

    static bool IsPackaged(string aumid) { return aumid.Contains("!") && !aumid.Contains("\\"); }

    static string ExeFor(string aumid)
    {
        try
        {
            if (aumid.Contains("\\"))
            {
                // "{KnownFolderGUID}\rest\app.exe" or a plain path
                string rest = aumid;
                if (rest.StartsWith("{"))
                {
                    int i = rest.IndexOf('}');
                    string guid = rest.Substring(0, i + 1).ToUpperInvariant();
                    rest = rest.Substring(i + 2);
                    string root = guid == "{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}" ? Environment.SystemDirectory
                                : guid == "{6D809377-6AF0-444B-8957-A3773F02200E}" ? Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles)
                                : guid == "{7C5A40EF-A0FB-4BFC-874A-C0F2E0B9FA8E}" ? Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86)
                                : null;
                    if (root == null) return null;
                    rest = Path.Combine(root, rest);
                }
                return File.Exists(rest) ? rest : null;
            }
            if (IsPackaged(aumid))
            {
                // running process of that package (e.g. Claude_xxx!Claude -> Claude.exe)
                string fam = aumid.Substring(0, aumid.IndexOf('!'));
                foreach (var p in Process.GetProcesses())
                {
                    try
                    {
                        string f = p.MainModule.FileName;
                        if (f.IndexOf(@"\WindowsApps\", StringComparison.OrdinalIgnoreCase) >= 0 &&
                            f.IndexOf("_" + fam.Substring(fam.LastIndexOf('_') + 1), StringComparison.OrdinalIgnoreCase) >= 0 &&
                            f.IndexOf(fam.Substring(0, fam.LastIndexOf('_')), StringComparison.OrdinalIgnoreCase) >= 0)
                            return f;
                    }
                    catch { }
                }
            }
        }
        catch { }
        return null;
    }

    [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)]
    static extern int SHLoadIndirectString(string src, StringBuilder buf, int cch, IntPtr reserved);

    // Names of system senders whose package is not installed (e.g. the Store's install service on LTSC)
    static readonly Dictionary<string, string> KnownNames = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
    {
        { "Microsoft.WindowsStore", "Microsoft Store" },
        { "Microsoft.Windows.SecHealthUI", "Безопасность Windows" },
        { "Windows.SystemToast.SecurityAndMaintenance", "Центр поддержки" },
        { "Windows.SystemToast.WindowsUpdate", "Центр обновления Windows" },
        { "Windows.SystemToast.AutoPlay", "Автозапуск" },
        { "Windows.SystemToast.BackgroundAccess", "Фоновые приложения" },
        { "Windows.SystemToast.Suggested", "Windows" },
    };

    static string PackageDisplayName(string name, string publisherId)
    {
        const string repo = @"Software\Classes\Local Settings\Software\Microsoft\Windows\CurrentVersion\AppModel\Repository\Packages";
        using (var k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(repo))
        {
            if (k == null) return null;
            foreach (string full in k.GetSubKeyNames())
            {
                if (!full.StartsWith(name + "_", StringComparison.OrdinalIgnoreCase) ||
                    !full.EndsWith("_" + publisherId, StringComparison.OrdinalIgnoreCase)) continue;
                using (var p = k.OpenSubKey(full))
                {
                    string dn = p == null ? null : p.GetValue("DisplayName") as string;
                    if (string.IsNullOrEmpty(dn)) continue;
                    if (dn.StartsWith("@"))
                    {
                        var sb = new StringBuilder(512);
                        if (SHLoadIndirectString(dn, sb, sb.Capacity, IntPtr.Zero) != 0 || sb.Length == 0) continue;
                        dn = sb.ToString();
                    }
                    return dn;
                }
            }
        }
        return null;
    }

    static string NameFor(string aumid, string exe)
    {
        try
        {
            string key = IsPackaged(aumid) ? aumid.Substring(0, aumid.IndexOf('!')) : aumid;
            int u = key.LastIndexOf('_');
            string pkgName = IsPackaged(aumid) && u > 0 ? key.Substring(0, u) : key;
            string known;
            if (KnownNames.TryGetValue(pkgName, out known)) return known;
            if (IsPackaged(aumid) && u > 0)
            {
                string dn = PackageDisplayName(pkgName, key.Substring(u + 1));
                if (!string.IsNullOrEmpty(dn)) return dn;
            }
            if (exe != null)
            {
                var v = FileVersionInfo.GetVersionInfo(exe);
                if (!string.IsNullOrEmpty(v.FileDescription)) return v.FileDescription;
                if (!string.IsNullOrEmpty(v.ProductName)) return v.ProductName;
            }
            if (aumid.Contains("\\")) return Path.GetFileNameWithoutExtension(aumid);
            // "Publisher.Some.App" -> "Some App"
            string s = pkgName;
            int dot = s.IndexOf('.');
            if (dot > 0 && dot < s.Length - 1) s = s.Substring(dot + 1);
            return s.Replace('.', ' ');
        }
        catch { return aumid; }
    }

    static void Open(string aumid, string exe)
    {
        try
        {
            if (IsPackaged(aumid)) { uint pid; ((IApplicationActivationManager)new ApplicationActivationManager()).ActivateApplication(aumid, null, 0, out pid); return; }
            if (exe != null) Process.Start(exe);
        }
        catch { }
    }

    // ---------------- balloons ----------------
    static NotifyIcon tray;
    static readonly Queue<Toast> queue = new Queue<Toast>();
    static Toast current;
    static string currentExe;
    static System.Windows.Forms.Timer hideTimer;

    static void ShowNext()
    {
        if (current != null || queue.Count == 0) return;
        current = queue.Dequeue();
        currentExe = ExeFor(current.App);
        Icon icon = null;
        try { if (currentExe != null) icon = Icon.ExtractAssociatedIcon(currentExe); } catch { }
        tray.Icon = icon ?? SystemIcons.Information;
        string name = NameFor(current.App, currentExe);
        tray.Text = name.Length > 63 ? name.Substring(0, 63) : name;
        tray.Visible = true;
        // one-line toasts: app name as the title, the text below it
        string title = current.Body.Length > 0 ? current.Title : name;
        string body = current.Body.Length > 0 ? current.Body : current.Title;
        tray.ShowBalloonTip(10000, Trim(title, 63), Trim(body, 255), ToolTipIcon.Info);
        hideTimer.Start(); // fallback if the shell never reports the balloon closing
    }

    static string Trim(string s, int n) { return s.Length > n ? s.Substring(0, n - 1) + "…" : s; }

    static void Done()
    {
        hideTimer.Stop();
        tray.Visible = false;
        current = null;
        ShowNext();
    }

    [STAThread]
    static void Main(string[] args)
    {
        if (args.Length > 0 && args[0] == "--dump")
        {
            // ToastBalloons.exe --dump <file>: writes how the stored toasts would be shown
            var sb = new StringBuilder();
            var all = Read(0) ?? new List<Toast>();
            foreach (var t in all.GetRange(Math.Max(0, all.Count - 15), Math.Min(15, all.Count)))
                sb.AppendFormat("{0} | {1} | [{2}] | [{3}]\r\n", t.Order, NameFor(t.App, ExeFor(t.App)), t.Title, t.Body);
            File.WriteAllText(args.Length > 1 ? args[1] : "toasts.txt", sb.ToString(), Encoding.UTF8);
            return;
        }
        bool first;
        using (new Mutex(true, @"Local\Win7Tools.ToastBalloons", out first))
        {
            if (!first) return;
            tray = new NotifyIcon();
            hideTimer = new System.Windows.Forms.Timer { Interval = 15000 };
            hideTimer.Tick += delegate { Done(); };
            tray.BalloonTipClicked += delegate { var t = current; var e = currentExe; Done(); if (t != null) Open(t.App, e); };
            tray.BalloonTipClosed += delegate { Done(); };
            tray.MouseClick += delegate { var t = current; var e = currentExe; Done(); if (t != null) Open(t.App, e); };

            // start after what is already in the database
            long last = 0;
            var existing = Read(0);
            if (existing != null) foreach (var t in existing) last = Math.Max(last, t.Order);

            var poll = new System.Windows.Forms.Timer { Interval = 1000 };
            poll.Tick += delegate
            {
                var fresh = Read(last);
                if (fresh == null) return;
                foreach (var t in fresh)
                {
                    last = Math.Max(last, t.Order);
                    if (t.Title.Length == 0 && t.Body.Length == 0) continue;
                    queue.Enqueue(t);
                }
                ShowNext();
            };
            poll.Start();
            Application.Run();
            tray.Visible = false;
        }
    }
}
