using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

public static class DebugHarness
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO { public int cb; public string lpReserved; public string lpDesktop; public string lpTitle; public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags; public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError; }
    [StructLayout(LayoutKind.Sequential)]
    struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }

    [StructLayout(LayoutKind.Explicit, Size = 176)]
    struct DEBUG_EVENT
    {
        [FieldOffset(0)] public uint dwDebugEventCode;
        [FieldOffset(4)] public int dwProcessId;
        [FieldOffset(8)] public int dwThreadId;
        // union starts at offset 16 on x64
        [FieldOffset(16)] public uint ExceptionCode;        // EXCEPTION_DEBUG_INFO.ExceptionRecord.ExceptionCode
        [FieldOffset(24)] public long ExceptionRecordPtr;
        [FieldOffset(32)] public long ExceptionAddress;
        [FieldOffset(16)] public long DebugStringPtr;        // OUTPUT_DEBUG_STRING_INFO.lpDebugStringData
        [FieldOffset(24)] public ushort fUnicode;
        [FieldOffset(26)] public ushort nDebugStringLength;
        [FieldOffset(168)] public uint dwFirstChance;        // EXCEPTION_DEBUG_INFO.dwFirstChance (after EXCEPTION_RECORD, 152 bytes)
        [FieldOffset(16)] public long hFileForLoadDll;       // LOAD_DLL_DEBUG_INFO.hFile
        [FieldOffset(16)] public long hFileForCreateProcess; // CREATE_PROCESS_DEBUG_INFO.hFile
    }

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    static extern bool CreateProcess(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, uint flags, IntPtr env, string cwd, ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll")] static extern bool WaitForDebugEvent(out DEBUG_EVENT e, uint ms);
    [DllImport("kernel32.dll")] static extern bool ContinueDebugEvent(int pid, int tid, uint status);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, int size, out IntPtr read);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr h, uint code);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool DebugSetProcessKillOnExit(bool kill);

    delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, EnumWindowsProc cb, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hWnd, out int pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr hWnd, StringBuilder sb, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr hWnd, StringBuilder sb, int n);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr hWnd, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr hWnd, out RECT r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr hWnd, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr hWnd, ref POINT p);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr hWnd, int cmd);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr hWnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
    public static int resizeSeconds = 0;
    public static int minimizeSeconds = 0; // minimizes the window at this time, and restores it 3 seconds later

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
    struct DEVMODE
    {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
        public short dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
        public int dmFields, dmPositionX, dmPositionY, dmDisplayOrientation, dmDisplayFixedOutput;
        public short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
        public short dmLogPixels;
        public int dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
        public int dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2, dmPanningWidth, dmPanningHeight;
    }
    [DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern bool EnumDisplaySettings(string deviceName, int modeNum, ref DEVMODE devMode);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }

    // --- Symbolized stack traces ---
    [DllImport("kernel32.dll")] static extern IntPtr OpenThread(uint access, bool inherit, int tid);
    [DllImport("kernel32.dll")] static extern bool GetThreadContext(IntPtr hThread, IntPtr ctx);
    [DllImport("kernel32.dll")] static extern uint SuspendThread(IntPtr hThread);
    [DllImport("kernel32.dll")] static extern uint ResumeThread(IntPtr hThread);
    [DllImport("dbghelp.dll", SetLastError = true)] static extern bool SymInitialize(IntPtr hProcess, string searchPath, bool invade);
    [DllImport("dbghelp.dll")] static extern uint SymSetOptions(uint opts);
    [DllImport("dbghelp.dll")] static extern bool SymRefreshModuleList(IntPtr hProcess);
    [DllImport("dbghelp.dll", SetLastError = true)] static extern bool SymFromAddr(IntPtr hProcess, ulong addr, out ulong disp, IntPtr symbolInfo);
    [DllImport("dbghelp.dll", SetLastError = true)] static extern bool SymGetLineFromAddr64(IntPtr hProcess, ulong addr, out uint disp, IntPtr line);
    [DllImport("dbghelp.dll")] static extern IntPtr SymFunctionTableAccess64(IntPtr hProcess, ulong addrBase);
    [DllImport("dbghelp.dll")] static extern ulong SymGetModuleBase64(IntPtr hProcess, ulong addr);
    delegate IntPtr FuncTableAccess(IntPtr hProcess, ulong addrBase);
    delegate ulong GetModuleBase(IntPtr hProcess, ulong addr);
    [DllImport("dbghelp.dll", SetLastError = true)] static extern bool StackWalk64(uint machine, IntPtr hProcess, IntPtr hThread, IntPtr stackFrame, IntPtr ctx, IntPtr readMem, FuncTableAccess fta, GetModuleBase gmb, IntPtr translate);

    static bool symInit = false;
    static string Symbolize(ulong addr)
    {
        IntPtr si = Marshal.AllocHGlobal(88 + 1024);
        try
        {
            for (int i = 0; i < 88 + 1024; i++) Marshal.WriteByte(si, i, 0);
            Marshal.WriteInt32(si, 0, 88);        // SizeOfStruct
            Marshal.WriteInt32(si, 80, 1000);     // MaxNameLen
            ulong disp;
            string name = SymFromAddr(hProcess, addr, out disp, si) ? Marshal.PtrToStringAnsi(si + 84) + "+0x" + disp.ToString("X") : "0x" + addr.ToString("X");
            IntPtr line = Marshal.AllocHGlobal(40);
            for (int i = 0; i < 40; i++) Marshal.WriteByte(line, i, 0);
            Marshal.WriteInt32(line, 0, 40);
            uint ldisp;
            if (SymGetLineFromAddr64(hProcess, addr, out ldisp, line))
                name += "  (" + Marshal.PtrToStringAnsi(Marshal.ReadIntPtr(line, 24)) + ":" + Marshal.ReadInt32(line, 16) + ")";
            Marshal.FreeHGlobal(line);
            return name;
        }
        finally { Marshal.FreeHGlobal(si); }
    }

    static void LogStack(int tid)
    {
        if (!symInit) { SymSetOptions(0x2 | 0x4 | 0x10); symInit = SymInitialize(hProcess, null, true); }
        SymRefreshModuleList(hProcess);
        IntPtr hThread = OpenThread(0x0002 | 0x0008 | 0x0010 | 0x0040, false, tid); // SUSPEND_RESUME | GET_CONTEXT | SET_CONTEXT | QUERY_INFORMATION
        SuspendThread(hThread); // The thread may be running (e.g. when logging the stack of a hung process)
        IntPtr ctxRaw = Marshal.AllocHGlobal(1232 + 16);
        IntPtr ctx = new IntPtr((ctxRaw.ToInt64() + 15) & ~15L);
        for (int i = 0; i < 1232; i++) Marshal.WriteByte(ctx, i, 0);
        Marshal.WriteInt32(ctx, 0x30, 0x10000B); // CONTEXT_FULL (AMD64)
        if (!GetThreadContext(hThread, ctx)) { Log("[harness] GetThreadContext failed"); return; }
        ulong rip = (ulong)Marshal.ReadInt64(ctx, 0xF8), rsp = (ulong)Marshal.ReadInt64(ctx, 0x98), rbp = (ulong)Marshal.ReadInt64(ctx, 0xA0);
        IntPtr frame = Marshal.AllocHGlobal(264);
        for (int i = 0; i < 264; i++) Marshal.WriteByte(frame, i, 0);
        // STACKFRAME64: AddrPC(0), AddrReturn(16), AddrFrame(32), AddrStack(48); ADDRESS64 = {Offset u64, Segment u16, Mode u32}
        Marshal.WriteInt64(frame, 0, (long)rip); Marshal.WriteInt32(frame, 12, 3);
        Marshal.WriteInt64(frame, 32, (long)rbp); Marshal.WriteInt32(frame, 44, 3);
        Marshal.WriteInt64(frame, 48, (long)rsp); Marshal.WriteInt32(frame, 60, 3);
        FuncTableAccess fta = SymFunctionTableAccess64; GetModuleBase gmb = SymGetModuleBase64;
        for (int n = 0; n < 32; n++)
        {
            if (!StackWalk64(0x8664, hProcess, hThread, frame, ctx, IntPtr.Zero, fta, gmb, IntPtr.Zero)) break;
            ulong pc = (ulong)Marshal.ReadInt64(frame, 0);
            if (pc == 0) break;
            Log("    #" + n + " " + Symbolize(pc));
        }
        ResumeThread(hThread);
        CloseHandle(hThread);
    }

    const uint DEBUG_ONLY_THIS_PROCESS = 0x2;
    const uint EXCEPTION_DEBUG_EVENT = 1, CREATE_PROCESS_DEBUG_EVENT = 3, EXIT_PROCESS_DEBUG_EVENT = 5, LOAD_DLL_DEBUG_EVENT = 6, OUTPUT_DEBUG_STRING_EVENT = 8;
    const uint DBG_CONTINUE = 0x00010002, DBG_EXCEPTION_NOT_HANDLED = 0x80010001;
    const uint WM_CLOSE = 0x10, BM_CLICK = 0xF5;

    static StreamWriter log;
    static void Log(string s) { lock (log) { log.WriteLine(s); log.Flush(); } }

    static IntPtr hProcess;
    static int processId;
    static int mainThreadId;
    static bool terminating;
    static volatile bool exited;
    public static int timeoutSeconds = 30; // Time allowed for the process to exit after closing it
    public static string appArgs = "";     // Command line arguments passed to the app (e.g. "-api nvrhi_d3d11")

    public static int Run(string exe, string cwd, string logPath, string shotPath, int screenshotSeconds, int closeSeconds, string keysAfterShot)
    {
        // Static state persists across runs within the same PowerShell session
        exited = false;
        symInit = false;
        terminating = false;
        mainThreadId = 0;
        log = new StreamWriter(logPath, false, Encoding.UTF8);
        var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si);
        PROCESS_INFORMATION pi;
        string cmdLine = "\"" + exe + "\"" + (string.IsNullOrEmpty(appArgs) ? "" : " " + appArgs);
        Log("command line: " + cmdLine);
        // Processes started under a debugger use the Windows debug heap, which serializes allocations across threads and
        // made multi-threaded DXC shader compilation ~30 times slower. Visual Studio disables it by default too.
        // The app inherits this environment variable.
        Environment.SetEnvironmentVariable("_NO_DEBUG_HEAP", "1");
        if (!CreateProcess(exe, cmdLine, IntPtr.Zero, IntPtr.Zero, false, DEBUG_ONLY_THIS_PROCESS, IntPtr.Zero, cwd, ref si, out pi))
        { Log("CreateProcess failed " + Marshal.GetLastWin32Error()); log.Close(); return 1; }
        hProcess = pi.hProcess; processId = pi.dwProcessId;
        DebugSetProcessKillOnExit(true);

        var sw = Stopwatch.StartNew();
        var watcher = new Thread(() => WatchWindows(sw, shotPath, screenshotSeconds, closeSeconds));
        watcher.IsBackground = true; watcher.Start();

        int breakpoints = 0, cppExceptions = 0;
        bool firstBreak = true;
        while (!exited)
        {
            DEBUG_EVENT e;
            if (!WaitForDebugEvent(out e, 500))
            {
                if (!terminating && sw.Elapsed.TotalSeconds > closeSeconds + timeoutSeconds)
                {
                    terminating = true;
                    Log(string.Format("[{0,7:F2}] [harness] timeout, main thread call stack:", sw.Elapsed.TotalSeconds));
                    try { LogStack(mainThreadId); } catch (Exception ex) { Log("[harness] stack failed: " + ex.Message); }
                    Log("[harness] terminating");
                    TerminateProcess(hProcess, 1);
                }
                continue;
            }
            uint status = DBG_CONTINUE;
            switch (e.dwDebugEventCode)
            {
                case OUTPUT_DEBUG_STRING_EVENT:
                    {
                        int len = e.nDebugStringLength;
                        byte[] buf = new byte[e.fUnicode != 0 ? len * 2 : len];
                        IntPtr read;
                        ReadProcessMemory(hProcess, new IntPtr(e.DebugStringPtr), buf, buf.Length, out read);
                        string s = e.fUnicode != 0 ? Encoding.Unicode.GetString(buf) : Encoding.Default.GetString(buf);
                        Log(string.Format("[{0,7:F2}] {1}", sw.Elapsed.TotalSeconds, s.TrimEnd('\0', '\r', '\n')));
                        break;
                    }
                case EXCEPTION_DEBUG_EVENT:
                    {
                        uint code = e.ExceptionCode;
                        bool first = e.dwFirstChance != 0;
                        if (code == 0x80000003 || code == 0x4000001F || code == 0x0000087A) // breakpoint / D3D12 debug layer break
                        {
                            if (firstBreak) { firstBreak = false; }
                            else { breakpoints++; Log(string.Format("[{0,7:F2}] [harness] BREAKPOINT at 0x{1:X}", sw.Elapsed.TotalSeconds, e.ExceptionAddress)); }
                            status = DBG_CONTINUE;
                        }
                        else if (code == 0xE06D7363) // C++ exception: logged with its call stack (the first 20), and passed to the app
                        {
                            if (first && cppExceptions++ < 20)
                            {
                                Log(string.Format("[{0,7:F2}] [harness] C++ EXCEPTION at 0x{1:X}", sw.Elapsed.TotalSeconds, e.ExceptionAddress));
                                try { LogStack(e.dwThreadId); } catch (Exception ex) { Log("[harness] stack failed: " + ex.Message); }
                            }
                            status = DBG_EXCEPTION_NOT_HANDLED;
                        }
                        else if (code == 0x406D1388 || code == 0x40010006 || code == 0x4001000A) // thread name, DBG_PRINTEXCEPTION
                        {
                            status = DBG_EXCEPTION_NOT_HANDLED;
                        }
                        else
                        {
                            Log(string.Format("[{0,7:F2}] [harness] EXCEPTION 0x{1:X8} at 0x{2:X} firstChance={3}", sw.Elapsed.TotalSeconds, code, e.ExceptionAddress, first));
                            if (first) { try { LogStack(e.dwThreadId); } catch (Exception ex) { Log("[harness] stack failed: " + ex.Message); } }
                            if (first) { try { foreach (ProcessModule m in Process.GetProcessById(processId).Modules) { long b = m.BaseAddress.ToInt64(); if (e.ExceptionAddress >= b && e.ExceptionAddress < b + m.ModuleMemorySize) Log("[harness] faulting module: " + m.FileName); } } catch (Exception ex) { Log("[harness] module lookup failed: " + ex.Message); } }
                            status = DBG_EXCEPTION_NOT_HANDLED;
                            if (!first) { Log("[harness] unhandled exception, terminating"); TerminateProcess(hProcess, 2); }
                        }
                        break;
                    }
                case CREATE_PROCESS_DEBUG_EVENT:
                    mainThreadId = e.dwThreadId;
                    if (e.hFileForCreateProcess != 0) CloseHandle(new IntPtr(e.hFileForCreateProcess));
                    break;
                case LOAD_DLL_DEBUG_EVENT:
                    if (e.hFileForLoadDll != 0) CloseHandle(new IntPtr(e.hFileForLoadDll));
                    break;
                case EXIT_PROCESS_DEBUG_EVENT:
                    Log(string.Format("[{0,7:F2}] [harness] process exited", sw.Elapsed.TotalSeconds));
                    exited = true;
                    break;
            }
            ContinueDebugEvent(e.dwProcessId, e.dwThreadId, status);
        }
        Log("[harness] breakpoints hit: " + breakpoints);
        log.Close();
        return 0;
    }

    static List<IntPtr> GetProcessWindows()
    {
        var list = new List<IntPtr>();
        EnumWindows((h, l) => { int pid; GetWindowThreadProcessId(h, out pid); if (pid == processId && IsWindowVisible(h)) list.Add(h); return true; }, IntPtr.Zero);
        return list;
    }

    static string ClassOf(IntPtr h) { var sb = new StringBuilder(256); GetClassName(h, sb, 256); return sb.ToString(); }
    static string TextOf(IntPtr h) { var sb = new StringBuilder(4096); GetWindowText(h, sb, 4096); return sb.ToString(); }

    static void WatchWindows(Stopwatch sw, string shotPath, int screenshotSeconds, int closeSeconds)
    {
        bool shotTaken = false, closeSent = false, resized = false, minimized = false, restored = false;
        var seenDialogs = new HashSet<IntPtr>();
        var lastRects = new Dictionary<IntPtr, RECT>();
        string lastDisplayMode = "";
        while (!exited)
        {
            Thread.Sleep(100);

            // Log display mode changes of the primary display (e.g. exclusive fullscreen mode switches)
            var dm = new DEVMODE(); dm.dmSize = (short)Marshal.SizeOf(typeof(DEVMODE));
            if (EnumDisplaySettings(null, -1 /* ENUM_CURRENT_SETTINGS */, ref dm))
            {
                string mode = string.Format("{0}x{1}@{2}Hz", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency);
                if (mode != lastDisplayMode)
                {
                    lastDisplayMode = mode;
                    Log(string.Format("[{0,7:F2}] [harness] display mode {1}", sw.Elapsed.TotalSeconds, mode));
                }
            }

            // Log window size changes (e.g. GITechDemo maximizes its window once loading is done)
            foreach (var h in GetProcessWindows())
            {
                if (ClassOf(h) == "#32770" || ClassOf(h) == "ConsoleWindowClass") continue;
                RECT r; GetWindowRect(h, out r);
                RECT prev;
                if (!lastRects.TryGetValue(h, out prev) || prev.L != r.L || prev.T != r.T || prev.R != r.R || prev.B != r.B)
                {
                    lastRects[h] = r;
                    Log(string.Format("[{0,7:F2}] [harness] window '{1}' rect {2},{3},{4},{5}", sw.Elapsed.TotalSeconds, TextOf(h), r.L, r.T, r.R, r.B));
                }
            }
            foreach (var h in GetProcessWindows())
            {
                if (ClassOf(h) == "#32770")
                {
                    // Assert / message box: log its text and press Ignore (or the last button)
                    var texts = new List<string>();
                    IntPtr ignoreBtn = IntPtr.Zero, anyBtn = IntPtr.Zero;
                    EnumChildWindows(h, (c, l) =>
                    {
                        string cls = ClassOf(c), txt = TextOf(c);
                        if (cls == "Static" && txt.Length > 0) texts.Add(txt);
                        if (cls == "Button") { anyBtn = c; if (txt.Replace("&", "") == "Ignore") ignoreBtn = c; }
                        return true;
                    }, IntPtr.Zero);
                    if (!seenDialogs.Contains(h))
                    {
                        seenDialogs.Add(h);
                        Log(string.Format("[{0,7:F2}] [harness] DIALOG '{1}': {2}", sw.Elapsed.TotalSeconds, TextOf(h), string.Join(" | ", texts).Replace("\n", " ")));
                    }
                    IntPtr btn = ignoreBtn != IntPtr.Zero ? ignoreBtn : anyBtn;
                    if (btn != IntPtr.Zero) PostMessage(btn, BM_CLICK, IntPtr.Zero, IntPtr.Zero);
                }
            }

            if (!shotTaken && sw.Elapsed.TotalSeconds > screenshotSeconds)
            {
                shotTaken = true;
                foreach (var h in GetProcessWindows())
                {
                    if (ClassOf(h) == "#32770" || ClassOf(h) == "ConsoleWindowClass") continue;
                    try
                    {
                        RECT rc; GetClientRect(h, out rc);
                        POINT p = new POINT(); ClientToScreen(h, ref p);
                        int w = rc.R - rc.L, hh = rc.B - rc.T;
                        if (w < 64 || hh < 64) continue;
                        SetForegroundWindow(h);
                        Thread.Sleep(500);
                        using (var bmp = new Bitmap(w, hh))
                        using (var g = Graphics.FromImage(bmp))
                        {
                            IntPtr hdc = g.GetHdc();
                            bool ok = PrintWindow(h, hdc, 1 | 2); // PW_CLIENTONLY | PW_RENDERFULLCONTENT
                            g.ReleaseHdc(hdc);
                            Log("[harness] PrintWindow returned " + ok);
                            bmp.Save(shotPath, ImageFormat.Png);
                        }
                        RECT wr; GetWindowRect(h, out wr);
                        var screen = System.Windows.Forms.Screen.PrimaryScreen.Bounds;
                        using (var bmp2 = new Bitmap(screen.Width, screen.Height))
                        using (var g2 = Graphics.FromImage(bmp2))
                        {
                            g2.CopyFromScreen(screen.X, screen.Y, 0, 0, screen.Size);
                            bmp2.Save(shotPath.Replace(".png", "_screen.png"), ImageFormat.Png);
                        }
                        Log(string.Format("[harness] window rect {0},{1},{2},{3}", wr.L, wr.T, wr.R, wr.B));
                        Log(string.Format("[{0,7:F2}] [harness] screenshot of '{1}' ({2}x{3}) saved", sw.Elapsed.TotalSeconds, TextOf(h), w, hh));
                    }
                    catch (Exception ex) { Log("[harness] screenshot failed: " + ex.Message); }
                    break;
                }
            }

            if (!resized && resizeSeconds > 0 && sw.Elapsed.TotalSeconds > resizeSeconds)
            {
                resized = true;
                foreach (var h in GetProcessWindows())
                {
                    if (ClassOf(h) == "#32770" || ClassOf(h) == "ConsoleWindowClass") continue;
                    ShowWindow(h, 9); // SW_RESTORE
                    SetWindowPos(h, IntPtr.Zero, 100, 100, 1296, 759, 0x0004); // SWP_NOZORDER
                    Log(string.Format("[{0,7:F2}] [harness] resized window", sw.Elapsed.TotalSeconds));
                }
            }

            if (minimizeSeconds > 0 && (!minimized && sw.Elapsed.TotalSeconds > minimizeSeconds || !restored && sw.Elapsed.TotalSeconds > minimizeSeconds + 3))
            {
                bool restore = minimized;
                minimized = true;
                restored = restore;
                foreach (var h in GetProcessWindows())
                {
                    if (ClassOf(h) == "#32770" || ClassOf(h) == "ConsoleWindowClass") continue;
                    ShowWindow(h, restore ? 9 : 6); // SW_RESTORE / SW_MINIMIZE
                    if (restore) SetForegroundWindow(h);
                    Log(string.Format("[{0,7:F2}] [harness] {1} window", sw.Elapsed.TotalSeconds, restore ? "restored" : "minimized"));
                }
            }

            if (!closeSent && sw.Elapsed.TotalSeconds > closeSeconds)
            {
                closeSent = true;
                Log(string.Format("[{0,7:F2}] [harness] sending WM_CLOSE", sw.Elapsed.TotalSeconds));
                foreach (var h in GetProcessWindows())
                    if (ClassOf(h) != "#32770" && ClassOf(h) != "ConsoleWindowClass") PostMessage(h, WM_CLOSE, IntPtr.Zero, IntPtr.Zero);
            }
        }
    }
}
