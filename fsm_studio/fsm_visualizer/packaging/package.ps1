# Build, deploy and package FSM Studio into a Windows installer.
#
#   powershell -ExecutionPolicy Bypass -File packaging\package.ps1 [-Trim] [-Minimal]
#
# Produces build-release\fsm_studio-<version>-setup.exe (and a stable
# build-release\fsm_studio-latest-setup.exe copy).
# Requires: Qt 6.12.0 (MinGW 64-bit) + Inno Setup 6. If Qt lives elsewhere, pass
# -QtRoot (e.g. C:\Qt16) / -QtVer, or individually -QtDir / -MingwDir / -Ninja / -Iscc.

param(
    [string]$QtRoot   = "C:\Qt",        # Qt install root (holds <QtVer>\ and Tools\)
    [string]$QtVer    = "6.12.0",       # Qt version subfolder under the root
    [string]$QtDir    = "",             # default: <QtRoot>\<QtVer>\mingw_64
    [string]$MingwDir = "",             # default: <QtRoot>\Tools\mingw1310_64 (newest mingw*_64 if absent)
    [string]$Ninja    = "",             # default: <QtRoot>\Tools\Ninja\ninja.exe
    [string]$Iscc     = "",             # auto-detected below if empty
    [switch]$Trim,                      # drop clearly-unused files (translations, virtual keyboard)
    [switch]$Minimal,                   # also drop the software-GL fallback + unused Controls styles
                                        #   (smaller installer; needs a working GPU on the target)
    [string]$SignToolCmd = ""           # if set, code-sign the exe + installer (see README)
)
$ErrorActionPreference = "Stop"

# Resolve the Qt kit. Prefer the requested <QtVer>, but if it isn't installed on
# this machine (e.g. only a different Qt version is present, or Qt lives under C:\Qt16), fall back
# to the newest mingw_64 kit found under a known Qt root — so one script builds
# across machines.
$QtRoots = @($QtRoot, "C:\Qt", "C:\Qt16", "D:\Qt", "D:\Qt16") |
    Where-Object { Test-Path $_ } | Select-Object -Unique
if (-not $QtDir) {
    $hit = $QtRoots | Where-Object { Test-Path (Join-Path $_ "$QtVer\mingw_64") } | Select-Object -First 1
    if ($hit) {
        $QtRoot = $hit
    } else {
        $kits = foreach ($r in $QtRoots) {
            Get-ChildItem $r -Directory -ErrorAction SilentlyContinue |
                Where-Object { Test-Path (Join-Path $_.FullName "mingw_64") } |
                ForEach-Object {
                    $v = $null
                    if ([version]::TryParse($_.Name, [ref]$v)) {
                        [pscustomobject]@{ Root = $r; Ver = $_.Name; V = $v }
                    }
                }
        }
        $best = $kits | Sort-Object V -Descending | Select-Object -First 1
        if ($best) {
            Write-Host "    Qt $QtVer not found; using $($best.Ver) under $($best.Root)"
            $QtRoot = $best.Root; $QtVer = $best.Ver
        }
    }
    $QtDir = Join-Path $QtRoot "$QtVer\mingw_64"
}
# Derive the compiler / ninja paths from the chosen root unless passed explicitly.
if (-not $MingwDir) {
    $MingwDir = Join-Path $QtRoot "Tools\mingw1310_64"
    if (-not (Test-Path $MingwDir)) {
        $m = Get-ChildItem (Join-Path $QtRoot "Tools") -Directory -Filter "mingw*_64" -ErrorAction SilentlyContinue |
             Sort-Object Name -Descending | Select-Object -First 1
        if ($m) { $MingwDir = $m.FullName }
    }
}
if (-not $Ninja)    { $Ninja = Join-Path $QtRoot "Tools\Ninja\ninja.exe" }
if (-not (Test-Path $QtDir)) {
    throw "No Qt mingw_64 kit found (looked for '$QtVer' and any version under C:\Qt, C:\Qt16, D:\Qt, D:\Qt16). Pass -QtDir, or -QtRoot/-QtVer."
}

# CMake bakes these tool paths verbatim into its generated *Compiler.cmake files;
# under CMake >= 4.0 a backslash sequence like "\Q" is rejected as an invalid
# string escape (e.g. windres.exe at C:\Qt\...). Normalise to forward slashes
# (accepted everywhere on Windows) so a fresh configure doesn't choke.
$QtDir    = $QtDir    -replace '\\', '/'
$MingwDir = $MingwDir -replace '\\', '/'
$Ninja    = $Ninja    -replace '\\', '/'

if (-not $Iscc) {
    # Find ISCC.exe under any "Inno Setup <n>" folder (newest major first), so a
    # v6 or v7 install is picked up without -Iscc.
    $Iscc = @("${env:ProgramFiles(x86)}", "${env:ProgramFiles}", "${env:LOCALAPPDATA}\Programs") |
        Where-Object { $_ -and (Test-Path $_) } |
        ForEach-Object { Get-ChildItem -LiteralPath $_ -Directory -Filter "Inno Setup *" -ErrorAction SilentlyContinue } |
        Sort-Object { $n = $_.Name -replace '\D'; if ($n) { [int]$n } else { 0 } } -Descending |
        ForEach-Object { Join-Path $_.FullName "ISCC.exe" } |
        Where-Object { Test-Path $_ } | Select-Object -First 1
}
$pkg  = $PSScriptRoot
$root = Split-Path -Parent $pkg          # fsm_visualizer\
$bld  = Join-Path $root "build-release"
$dist = Join-Path $bld  "dist"

Write-Host "==> Configuring + building (Release)"
cmake -S $root -B $bld -G Ninja -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_CXX_COMPILER="$MingwDir/bin/g++.exe" `
    -DCMAKE_RC_COMPILER="$MingwDir/bin/windres.exe" `
    -DCMAKE_MAKE_PROGRAM="$Ninja" `
    -DCMAKE_PREFIX_PATH="$QtDir"
cmake --build $bld

Write-Host "==> Deploying Qt runtime (windeployqt)"
Remove-Item -Recurse -Force $dist -ErrorAction SilentlyContinue
New-Item -ItemType Directory $dist | Out-Null
$distExe = Join-Path $dist "appFsmStudio.exe"
Copy-Item (Join-Path $bld "appFsmStudio.exe") $dist
& "$QtDir/bin/windeployqt.exe" --release --compiler-runtime --qmldir "$root\qml" $distExe

Write-Host "==> Bundling example machines"
# Ship the sample DFA/NFA JSON (and their READMEs) next to the app so users can
# Load them after installing. installer.iss copies dist\* with recursesubdirs, so
# everything placed here lands in {app}\examples.
$examplesSrc = Join-Path $root "examples"
if (Test-Path $examplesSrc) {
    Copy-Item -Recurse -Force $examplesSrc (Join-Path $dist "examples")
} else {
    Write-Host "    (no examples folder found at $examplesSrc; skipping)"
}

function Drop($relPath) { Remove-Item -Recurse -Force (Join-Path $dist $relPath) -ErrorAction SilentlyContinue }

if ($Trim -or $Minimal) {
    Write-Host "==> Trimming unused files"
    # Not localised and doesn't use the virtual keyboard.
    Drop "translations"
    Drop "Qt6VirtualKeyboard.dll"
    Drop "qml\QtQuick\VirtualKeyboard"
    Drop "platforminputcontexts\qtvirtualkeyboardplugin.dll"
}
if ($Minimal) {
    Write-Host "==> Minimal: dropping software-GL fallback + unused Controls styles"
    # ~16 MB software OpenGL fallback (only needed where hardware GL is unavailable,
    # e.g. some VMs / Remote Desktop).
    Drop "opengl32sw.dll"
    # The app uses the Fusion style (set in main.cpp); drop the others.
    foreach ($style in @("Material","Universal","Imagine","FluentWinUI3","Windows")) {
        Drop "Qt6QuickControls2$style.dll"
        Drop "Qt6QuickControls2${style}StyleImpl.dll"
        Drop "qml\QtQuick\Controls\$style"
    }
}

if ($SignToolCmd) {
    Write-Host "==> Signing application exe"
    Invoke-Expression "$SignToolCmd `"$distExe`""
}

Write-Host "==> Compiling installer (Inno Setup)"
if (-not $Iscc -or -not (Test-Path $Iscc)) { throw "Inno Setup (ISCC.exe) not found. Install it or pass -Iscc <path>." }
# Single-source the installer version from the CMake project version so the
# installer's AppVersion / filename can't drift from the app's baked-in version.
$cmakeTxt = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
$verMatch = [regex]::Match($cmakeTxt, 'project\s*\(\s*fsm_studio\s+VERSION\s+([0-9][0-9.]*)')
if (-not $verMatch.Success) { throw "Could not read project VERSION from $root\CMakeLists.txt" }
$AppVersion = $verMatch.Groups[1].Value
Write-Host "    Version $AppVersion (from CMakeLists.txt)"
$isccArgs = @("/DAppVersion=$AppVersion", (Join-Path $pkg "installer.iss"))
if ($SignToolCmd) { $isccArgs = @("/DSIGN", "/Ssigntool=$SignToolCmd `$f") + $isccArgs }
& $Iscc @isccArgs

Write-Host "==> Writing 'latest' copy"
$built = Get-ChildItem (Join-Path $bld "fsm_studio-*-setup.exe") |
    Where-Object { $_.Name -notlike "*latest*" } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
Copy-Item $built.FullName (Join-Path $bld "fsm_studio-latest-setup.exe") -Force

Write-Host "==> Done. Installers:"
Get-ChildItem (Join-Path $bld "fsm_studio-*-setup.exe") | ForEach-Object {
    "{0,8:N1} MB  {1}" -f ($_.Length/1MB), $_.FullName | Write-Host
}
