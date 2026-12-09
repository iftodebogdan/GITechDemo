# DebugHarness

Small tools for testing and debugging GITechDemo without an interactive debugger. See also the "Verification tooling" section of `Code/Synesthesia3D/NVRHI/NVRHI_PORT_LOG.md`.

## run.ps1 / DebugHarness.cs

Runs GITechDemo under a minimal Win32 debugger written in C# (compiled on the fly with `Add-Type`). It:

- logs `OutputDebugString` output (D3D12 debug layer, NVRHI validation, `S3D_DBGPRINT`);
- continues past breakpoints and D3D12 debug layer breaks, logging them;
- logs the text of CRT assert dialogs and dismisses them ("Ignore");
- logs symbolized call stacks and the faulting module for exceptions;
- logs the first 20 C++ exceptions with their call stacks (they're passed on to the app; DXC throws and catches a few internally while compiling);
- logs window size changes (GITechDemo shows its window once loading is done) and display mode changes of the primary display (e.g. exclusive fullscreen mode switches);
- optionally resizes the window (`-ResizeSeconds`) or minimizes it and restores it 3 s later (`-MinimizeSeconds`), takes a screenshot and closes the app;
- if the app doesn't exit within `-TimeoutSeconds` (default 30) after being closed, logs the main thread's call stack and terminates it.

The app is started with `_NO_DEBUG_HEAP=1`. Otherwise Windows uses its debug heap for processes started under a debugger, which serializes allocations across threads and made the multi-threaded DXC shader compilation ~30 times slower. Visual Studio disables the debug heap by default as well.

Window size changes can be logged slightly out of order, with later timestamps than the lines that follow them. Use the earliest `window` line as the load time indicator.

```powershell
.\run.ps1 -Config Debug -ShotSeconds 60 -CloseSeconds 75 [-ResizeSeconds 50] [-MinimizeSeconds 30] [-TimeoutSeconds 30] [-Tag name] [-AppArgs "-api nvrhi_d3d11"]
```

`-AppArgs` is passed to GITechDemo's command line, e.g. `-api <name>` to select the renderer backend. The names are `null`, `d3d9`, `d3d9on12`, `nvrhi_d3d11`, `nvrhi_d3d12` (the default) and `nvrhi_vulkan`. Unknown names, and backends disabled in Synesthesia3D's `ResourceData.h`, fall back to the default with a warning in the log. The log starts with the full command line.

`PrintWindow` (used for screenshots) blocks while the app's main thread is busy, e.g. during the first Debug frames, where GPU-based validation makes pipeline creation slow. That delays the harness actions scheduled after it.

The app must have been built for the given configuration (x64). Outputs go to `Output\log_<Tag>.txt`, `Output\shot_<Tag>.png` (PrintWindow) and `Output\shot_<Tag>_screen.png` (GDI screen grab); `Output\` is ignored by git. The screen grab only shows the desktop wallpaper at the machine's console session, but it does capture the window over Remote Desktop, including D3D9 windows.

Screenshots use `PrintWindow` with `PW_RENDERFULLCONTENT`, which only works for flip-model swap chains (the NVRHI backends). D3D9 windows come out blank.

At the console session, Vulkan windows that cover the whole display can come out black in both screenshots (seen in Release builds, NVIDIA), although they're rendered correctly on screen. Use `-ResizeSeconds` (with `-ShotSeconds` after it) to take the screenshot of a smaller window.

## events.ps1

Lists the draw/clear events (with their global IDs) under a profile marker in a PIX event list. Use a Profile build, which has the markers.

```powershell
pixtool launch <exe> --working-directory=<repo>\Data take-capture --open save-capture cap.wpix save-event-list events.csv
.\events.ps1 -Csv events.csv -Marker "Post-Processing"
pixtool open-capture cap.wpix save-resource rt.dds --global-id=<ID> [--rtv=N]
```

## DdsScan.cs

Scans a 16-bit float DDS (e.g. a render target dumped with `pixtool save-resource`) for NaN/Inf values.

```powershell
Add-Type -Path .\DdsScan.cs
[DdsScan]::Scan("rt.dds", 4)   # channel count: 4 for RGBA16F, 2 for RG16F, ...
```
