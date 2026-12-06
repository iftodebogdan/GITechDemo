# Runs GITechDemo under a minimal Win32 debugger (see DebugHarness.cs), which:
#  - logs OutputDebugString output (D3D12 debug layer, NVRHI validation, S3D_DBGPRINT),
#  - continues past breakpoints / D3D12 debug layer breaks, logging them,
#  - logs and dismisses assert dialogs (presses "Ignore"),
#  - logs symbolized call stacks for exceptions,
#  - optionally resizes or minimizes/restores the window, takes a screenshot (flip model swap chains only) and closes the app.
#
# Usage: .\run.ps1 -Config Debug -ShotSeconds 60 -CloseSeconds 70 [-ResizeSeconds 50] [-MinimizeSeconds 30] [-Tag name] [-AppArgs "-api nvrhi_d3d11"]
# Outputs: Output\log_<Tag>.txt, Output\shot_<Tag>.png
param(
    [string]$Config = "Debug",
    [int]$ShotSeconds = 40,
    [int]$CloseSeconds = 50,
    [string]$Tag = "nvrhi",
    [int]$ResizeSeconds = 0,
    [int]$MinimizeSeconds = 0,  # minimizes the window at this time, and restores it 3 seconds later
    [int]$TimeoutSeconds = 30,  # time allowed for the app to exit after closing it, before it's terminated (the main thread's call stack is logged)
    [string]$AppArgs = ""       # command line arguments passed to the app, e.g. "-api nvrhi_d3d11"
)
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$exe = "$root\Bin\x64\$Config\GITechDemo\GITechDemo_x64_$Config.exe"
$out = "$PSScriptRoot\Output"
New-Item -ItemType Directory -Force $out | Out-Null
Add-Type -Path "$PSScriptRoot\DebugHarness.cs" -ReferencedAssemblies System.Drawing,System.Windows.Forms
[DebugHarness]::resizeSeconds = $ResizeSeconds
[DebugHarness]::minimizeSeconds = $MinimizeSeconds
[DebugHarness]::timeoutSeconds = $TimeoutSeconds
[DebugHarness]::appArgs = $AppArgs
[DebugHarness]::Run($exe, "$root\Data", "$out\log_$Tag.txt", "$out\shot_$Tag.png", $ShotSeconds, $CloseSeconds, "") | Out-Null
"log: $out\log_$Tag.txt"
