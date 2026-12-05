# Compiles every shader entry point in Data\shaders for each renderer backend's shader target, with the same compiler
# and defines the backend uses, and reports errors and warnings. Use it to check that shader changes still compile
# everywhere, without running every backend.
#
# Usage: .\check.ps1 [-Targets d3d9,nvrhi_d3d11,nvrhi_d3d12,nvrhi_vulkan] [-Filter "*.hlsl"] [-DebugDefine] [-AsmDir <dir>]
#   -Targets      targets to compile for (default: all). Target names match the -api command line names.
#   -Filter       which .hlsl files to compile (default: all of them)
#   -DebugDefine  also define DEBUG, like Debug and Profile builds do
#   -AsmDir       writes the disassembly of each entry point to <dir>\<target>\<file>_<stage>.asm (e.g. to diff the
#                 output of a shader refactoring)
# Exit code: the number of entry points that failed to compile.
param(
    [string[]]$Targets = @("d3d9", "nvrhi_d3d11", "nvrhi_d3d12", "nvrhi_vulkan"),
    [string]$Filter = "*.hlsl",
    [switch]$DebugDefine,
    [string]$AsmDir = ""
)

$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$shaderDir = "$root\Data\shaders"

# FXC comes with the Windows SDK (the same d3dcompiler_47.dll that the D3D11 backend loads); DXC is vendored
$fxc = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\fxc.exe" -ErrorAction SilentlyContinue |
    Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
$dxc = "$root\Code\Synesthesia3D\External\DXC\bin\x64\dxc.exe"
if (-not $fxc) { Write-Error "fxc.exe not found (Windows SDK)"; exit 1 }

# Compiler command line per target: D3D9 and D3D11 use FXC (SM3/SM5 bytecode), D3D12 and Vulkan use DXC (DXIL/SPIR-V)
function Get-CompilerArgs([string]$target, [string]$stage, [string]$file, [string]$asm)
{
    $defines = @("HLSL", $(if ($stage -eq "vs") { "VERTEX" } else { "PIXEL" }))
    if ($DebugDefine) { $defines += "DEBUG" }
    $entry = "$($stage)main"

    switch ($target)
    {
        "d3d9"         { $exe = $fxc; $profile = "$($stage)_3_0"; $defines += "D3D9" }
        "nvrhi_d3d11"  { $exe = $fxc; $profile = "$($stage)_5_0"; $defines += "NVRHI", "NVRHI_D3D11" }
        "nvrhi_d3d12"  { $exe = $dxc; $profile = "$($stage)_6_0"; $defines += "NVRHI", "NVRHI_D3D12" }
        "nvrhi_vulkan" { $exe = $dxc; $profile = "$($stage)_6_0"; $defines += "NVRHI", "NVRHI_VULKAN" }
        default        { throw "Unknown target '$target'" }
    }

    if ($exe -eq $fxc)
    {
        $a = @("/nologo", "/T", $profile, "/E", $entry, "/O3")
        $defines | ForEach-Object { $a += "/D", $_ }
        if ($asm) { $a += "/Fc", $asm } else { $a += "/Fo", "NUL" }
    }
    else
    {
        $a = @("-T", $profile, "-E", $entry, "-O3")
        if ($target -eq "nvrhi_vulkan") { $a += "-spirv", "-fspv-target-env=vulkan1.2", "-fvk-use-dx-layout" }
        $defines | ForEach-Object { $a += "-D", $_ }
        if ($asm) { $a += "-Fc", $asm } else { $a += "-Fo", "NUL" }
    }

    return @{ Exe = $exe; Args = $a + $file }
}

$failed = 0
$files = Get-ChildItem "$shaderDir\$Filter" | Sort-Object Name

foreach ($target in $Targets)
{
    $ok = 0; $warned = 0; $errors = 0
    if ($AsmDir) { New-Item -ItemType Directory -Force "$AsmDir\$target" | Out-Null }

    foreach ($f in $files)
    {
        foreach ($stage in "vs", "ps")
        {
            $asm = if ($AsmDir) { "$AsmDir\$target\$($f.BaseName)_$stage.asm" } else { "" }
            $c = Get-CompilerArgs $target $stage $f.FullName $asm
            $output = & $c.Exe $c.Args 2>&1 | ForEach-Object { "$_" }
            $messages = @($output | Where-Object { $_ -match "(error|warning)" -and $_ -notmatch "^compilation (succeeded|failed)" })

            if ($LASTEXITCODE -ne 0)
            {
                $errors++
                "[$target] FAILED: $($f.Name) ($stage)"
                $messages | ForEach-Object { "    $_" }
            }
            elseif ($messages.Count -gt 0)
            {
                $warned++
                "[$target] warnings: $($f.Name) ($stage)"
                $messages | ForEach-Object { "    $_" }
            }
            else
            {
                $ok++
            }
        }
    }

    "[$target] $($ok + $warned) of $($ok + $warned + $errors) entry points compiled ($warned with warnings, $errors failed)"
    $failed += $errors
}

exit $failed
