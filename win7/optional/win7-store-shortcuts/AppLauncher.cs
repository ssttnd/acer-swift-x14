using System;
using System.Runtime.InteropServices;
[ComImport, Guid("2e941141-7f97-4756-ba1d-9decde894a3d"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IApplicationActivationManager {
    int ActivateApplication([MarshalAs(UnmanagedType.LPWStr)] string appUserModelId, [MarshalAs(UnmanagedType.LPWStr)] string arguments, int options, out uint processId);
    int ActivateForFile(string a, IntPtr b, string c, out uint d);
    int ActivateForProtocol(string a, IntPtr b, out uint c);
}
[ComImport, Guid("45BA127D-10A8-46EA-8AB7-56EA9078943C")] class ApplicationActivationManager {}
static class Program {
    [STAThread] static int Main(string[] a) {
        if (a.Length < 1) return 2;
        uint pid; var m = (IApplicationActivationManager)new ApplicationActivationManager();
        int hr = m.ActivateApplication(a[0], a.Length > 1 ? string.Join(" ", a, 1, a.Length - 1) : null, 0, out pid);
        return hr;
    }
}
