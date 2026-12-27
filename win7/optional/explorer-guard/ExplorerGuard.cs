// ExplorerGuard: if the Windows 7 shell keeps crashing or the taskbar is gone, starts the
// Windows 10 explorer from a separate folder that Windhawk mods are kept out of.
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.Runtime.InteropServices; using System.Threading;
static class ExplorerGuard {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindow(string c, string n);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    static readonly string Dir = AppDomain.CurrentDomain.BaseDirectory;
    static readonly string Log = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "ExplorerGuard.log");
    static void Say(string s) { try { File.AppendAllText(Log, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss ") + s + "\r\n"); } catch { } }
    static uint TrayPid() { IntPtr h = FindWindow("Shell_TrayWnd", null); if (h == IntPtr.Zero) return 0; uint p; GetWindowThreadProcessId(h, out p); return p; }
    static void Main() {
        bool first; using (var mx = new Mutex(true, @"Local\Win7Tools.ExplorerGuard", out first)) {
            if (!first) return;
            string fallback = Path.Combine(Dir, "explorer.exe");
            Say("started, fallback present=" + File.Exists(fallback));
            var lost = new Queue<DateTime>(); uint last = 0; DateTime gone = DateTime.UtcNow; DateTime quiet = DateTime.MinValue;
            while (true) {
                Thread.Sleep(1000);
                uint pid = TrayPid(); DateTime now = DateTime.UtcNow;
                if (last != 0 && pid != last) { lost.Enqueue(now); Say("shell process " + last + " is gone"); }
                if (pid != 0) gone = now;
                last = pid;
                while (lost.Count > 0 && (now - lost.Peek()).TotalSeconds > 90) lost.Dequeue();
                bool crashing = lost.Count >= 3, missing = (now - gone).TotalSeconds > 25;
                if ((crashing || missing) && pid == 0 && now > quiet && File.Exists(fallback)) {
                    Say("fallback: " + (crashing ? "repeated crashes" : "no taskbar for 25 s"));
                    try { Process.Start(new ProcessStartInfo(fallback) { UseShellExecute = false }); } catch (Exception e) { Say("start failed: " + e.Message); }
                    lost.Clear(); quiet = now.AddSeconds(30); gone = now;
                }
            }
        }
    }
}
