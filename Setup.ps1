#Requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('core', 'development', 'all')][string]$ModuleProfile = 'core',
    [ValidateSet('x64', 'Win32')][string]$Arch = 'x64',
    [string]$Preset = '',
    [string]$Manifest = '',
    [switch]$SkipSubmodules,
    [switch]$SkipDependencies,
    [switch]$SkipCMakeInstall,
    [switch]$NoConfigure,
    [switch]$Build,
    [switch]$Test,
    [switch]$InstallTools,
    [switch]$DryRun
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$Repo = $PSScriptRoot
if (!$Manifest) { $Manifest = Join-Path $Repo 'Build/Bootstrap/dependencies.json' }
if (!(Test-Path -LiteralPath $Manifest -PathType Leaf)) { throw "Missing dependency manifest: $Manifest" }
$Config = Get-Content -LiteralPath $Manifest -Raw | ConvertFrom-Json
if ($Config.schema_version -ne 1) { throw 'Unsupported dependency manifest schema' }
$Root = Join-Path $Repo ('out/bootstrap/windows-' + $(if ($Arch -eq 'x64') { 'x64' } else { 'x86' }))
$BuildRoot = Join-Path $Root 'build'
$InstallRoot = Join-Path $Root 'install'
$ToolsRoot = Join-Path $Repo 'out/bootstrap/tools'
if (!$Preset) {
    $Preset = if ($Arch -eq 'Win32') { 'windows-msvc-win32' } else { [string]$Config.presets.windows }
}

function Write-Info([string]$Message) { Write-Host "[setup] $Message" }
function Invoke-Checked([string]$Exe, [string[]]$Arguments) {
    $printable = $Exe + ' ' + ($Arguments -join ' ')
    if ($DryRun) { Write-Info "[dry-run] $printable"; return }
    Write-Info $printable
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Command failed ($LASTEXITCODE): $printable" }
}
function Require-Command([string]$Name, [string]$Instructions) {
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    if ($DryRun) { Write-Info "[dry-run] Requires $Name. $Instructions"; return $Name }
    throw "Missing required executable $Name. $Instructions"
}
function Update-Path {
    $system = [Environment]::GetEnvironmentVariable('PATH', 'Machine')
    $user = [Environment]::GetEnvironmentVariable('PATH', 'User')
    $env:PATH = "$system;$user;$env:PATH"
    foreach ($path in @('C:\Program Files\Git\cmd', 'C:\Program Files\CMake\bin')) {
        if (Test-Path -LiteralPath $path) { $env:PATH = "$path;$env:PATH" }
    }
}
function Ensure-Tool([string]$Name, [string]$WingetId) {
    if (Get-Command $Name -ErrorAction SilentlyContinue) { return }
    if (!$InstallTools) { Require-Command $Name "Install $WingetId (winget install --id $WingetId --exact)" | Out-Null; return }
    $winget = Require-Command 'winget.exe' 'Install Windows App Installer / winget.'
    Invoke-Checked $winget @('install', '--id', $WingetId, '--exact', '--silent', '--accept-package-agreements', '--accept-source-agreements')
    if (!$DryRun) { Update-Path; Require-Command $Name "Restart the terminal after installing $WingetId" | Out-Null }
}
function Ensure-CMake {
    $min = [version]$Config.cmake.minimum
    $version = [string]$Config.cmake.portable_version
    $existing = Get-Command cmake -ErrorAction SilentlyContinue
    if ($existing) {
        $first = (& $existing.Source --version | Select-Object -First 1)
        if ($first -match '(\d+\.\d+\.\d+)' -and [version]$Matches[1] -ge $min) { return $existing.Source }
    }
    if ($SkipCMakeInstall) { throw "CMake >= $min is required. Download from https://cmake.org/download/" }
    $dir = Join-Path $ToolsRoot ('cmake-' + $version)
    $exe = Join-Path $dir 'bin/cmake.exe'
    if (!(Test-Path -LiteralPath $exe)) {
        $name = "cmake-$version-windows-x86_64.zip"
        $archive = Join-Path $Repo ("out/bootstrap/downloads/$name")
        $uri = "https://github.com/Kitware/CMake/releases/download/v$version/$name"
        if ($DryRun) {
            Write-Info "[dry-run] Download $uri to $archive; verify SHA256; unpack into $dir"
        } else {
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $archive) | Out-Null
            Invoke-WebRequest -Uri $uri -OutFile $archive -UseBasicParsing
            $actual = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
            $expected = [string]$Config.cmake.windows_x86_64_sha256
            if ($actual -ne $expected.ToLowerInvariant()) { throw "CMake archive hash mismatch: $actual" }
            $extract = Join-Path $Repo ('out/bootstrap/downloads/cmake-extracted-' + $version)
            if (Test-Path $extract) { Remove-Item -LiteralPath $extract -Recurse -Force }
            Expand-Archive -LiteralPath $archive -DestinationPath $extract -Force
            $inner = Join-Path $extract ('cmake-' + $version + '-windows-x86_64')
            if (!(Test-Path $inner)) { throw 'CMake archive does not contain expected root directory' }
            New-Item -ItemType Directory -Force -Path $ToolsRoot | Out-Null
            Move-Item -LiteralPath $inner -Destination $dir
            Remove-Item -LiteralPath $extract -Recurse -Force
        }
    }
    $env:PATH = "$(Join-Path $dir 'bin');$env:PATH"
    return $exe
}
function Enable-VSDevEnvironment {
    if ((Get-Command cl.exe -ErrorAction SilentlyContinue) -and (Get-Command nmake.exe -ErrorAction SilentlyContinue)) {
        $actualArch = [string]$env:VSCMD_ARG_TGT_ARCH
        $targetArch = if ($Arch -eq 'Win32') { 'x86' } else { 'x64' }
        if ($actualArch -eq $targetArch) { return }
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $vs = ''
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
    if (!$vs -and $InstallTools) {
        $winget = Require-Command 'winget.exe' 'Install Windows App Installer / winget.'
        $override = '--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
        Invoke-Checked $winget @('install', '--id', 'Microsoft.VisualStudio.2022.BuildTools', '--exact', '--accept-package-agreements', '--accept-source-agreements', '--override', $override)
        if (!$DryRun) {
            Update-Path
            $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        }
    }
    if (!$vs) {
        if ($DryRun) { Write-Info '[dry-run] Require Visual Studio C++ Build Tools (MSVC + Windows SDK + NMake)'; return }
        throw 'MSVC + Windows SDK not found. Install Visual Studio Desktop development with C++, or rerun -InstallTools.'
    }
    $devcmd = Join-Path $vs 'Common7/Tools/VsDevCmd.bat'
    if (!(Test-Path $devcmd)) { throw "Missing $devcmd" }
    $target = if ($Arch -eq 'Win32') { 'x86' } else { 'amd64' }
    if ($DryRun) { Write-Info "[dry-run] Initialize MSVC developer environment ($target) using $devcmd"; return }
    $cmdline = ('call "{0}" -no_logo -arch={1} && set' -f $devcmd, $target)
    $lines = & cmd.exe /d /c $cmdline
    if ($LASTEXITCODE -ne 0) { throw 'Could not initialize MSVC developer environment' }
    foreach ($line in $lines) {
        $pos = $line.IndexOf('=')
        if ($pos -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0, $pos), $line.Substring($pos + 1), 'Process') }
    }
    Require-Command 'cl.exe' 'MSVC developer environment initialization failed' | Out-Null
    Require-Command 'nmake.exe' 'NMake is part of the Visual Studio C++ tools' | Out-Null
}
function Initialize-Submodules {
    if ($SkipSubmodules) { return }
    if ((!(Test-Path (Join-Path $Repo '.gitmodules'))) -or (!(Test-Path (Join-Path $Repo '.git')))) {
        if (!$DryRun) { throw 'Expected a Git checkout with .gitmodules. Use git clone or -SkipSubmodules.' }
        Write-Info '[dry-run] A full Git checkout with .gitmodules is required'
    }
    $args = @('-C', $Repo, 'submodule', 'update', '--init', '--recursive')
    if ($ModuleProfile -ne 'all') {
        $paths = @($Config.submodules.core)
        if ($ModuleProfile -eq 'development') { $paths += @($Config.submodules.development) }
        $args += '--'
        $args += $paths
    }
    Invoke-Checked 'git.exe' $args
}
function Find-InstalledLibrary([string]$Base, [string[]]$Names) {
    if ($DryRun) { return (Join-Path $Base ('lib/' + $Names[0])) }
    foreach ($name in $Names) {
        $found = Get-ChildItem -LiteralPath $Base -Filter $name -Recurse -File -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { return $found.FullName }
    }
    throw "No expected library found under $Base (tried $($Names -join ', '))"
}
function Build-CMakeDependency([string]$Name, [string]$Source, [string]$Configuration, [string[]]$Options) {
    if (!(Test-Path (Join-Path $Source 'CMakeLists.txt')) -and !$DryRun) { throw "Missing pinned source: $Source" }
    $buildDir = Join-Path $BuildRoot "$Configuration/$Name"
    $prefix = Join-Path $InstallRoot $Configuration
    $args = @('-S', $Source, '-B', $buildDir, '-G', 'Ninja', ('-DCMAKE_BUILD_TYPE=' + $Configuration),
        '-DCMAKE_POLICY_VERSION_MINIMUM=3.5', ('-DCMAKE_INSTALL_PREFIX=' + $prefix),
        ('-DCMAKE_MSVC_RUNTIME_LIBRARY=' + $(if ($Configuration -eq 'Debug') { 'MultiThreadedDebugDLL' } else { 'MultiThreadedDLL' })))
    $args += $Options
    Invoke-Checked 'cmake.exe' $args
    Invoke-Checked 'cmake.exe' @('--build', $buildDir, '--parallel')
    Invoke-Checked 'cmake.exe' @('--install', $buildDir)
}
function Install-BZip2([string]$Configuration) {
    $version = [string]$Config.bzip2.version
    $archive = Join-Path $Repo ("out/bootstrap/downloads/bzip2-$version.tar.gz")
    $upstream = Join-Path $Root ("source/bzip2-$version")
    if (!(Test-Path (Join-Path $upstream 'makefile.msc'))) {
        if ($DryRun) {
            Write-Info "[dry-run] Download BZip2 $version; verify SHA512; extract to $upstream"
        } else {
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $archive) | Out-Null
            if (!(Test-Path $archive)) { Invoke-WebRequest -Uri $Config.bzip2.url -OutFile $archive -UseBasicParsing }
            $actual = (Get-FileHash -LiteralPath $archive -Algorithm SHA512).Hash.ToLowerInvariant()
            if ($actual -ne ([string]$Config.bzip2.sha512).ToLowerInvariant()) { throw "BZip2 archive SHA512 mismatch: $actual" }
            $sourceParent = Split-Path -Parent $upstream
            New-Item -ItemType Directory -Path $sourceParent -Force | Out-Null
            Invoke-Checked 'tar.exe' @('-xzf', $archive, '-C', $sourceParent)
        }
    }
    $working = Join-Path $BuildRoot "$Configuration/bzip2"
    if ($DryRun) { Write-Info "[dry-run] Copy BZip2 source into $working" }
    else {
        if (Test-Path $working) { Remove-Item $working -Recurse -Force }
        Copy-Item -LiteralPath $upstream -Destination $working -Recurse
    }
    $flags = if ($Configuration -eq 'Debug') { '-DWIN32 -MDd -Od -Zi -D_FILE_OFFSET_BITS=64 -nologo' } else { '-DWIN32 -MD -O2 -D_FILE_OFFSET_BITS=64 -nologo' }
    $old = Get-Location
    try {
        if (!$DryRun) { Set-Location -LiteralPath $working }
        Invoke-Checked 'nmake.exe' @('/f', 'makefile.msc', 'lib', ('CFLAGS=' + $flags))
    } finally { Set-Location $old }
    $prefix = Join-Path $InstallRoot $Configuration
    if ($DryRun) { Write-Info "[dry-run] Install BZip2 header/lib into $prefix" }
    else {
        New-Item -ItemType Directory -Force -Path (Join-Path $prefix 'lib') | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $prefix 'include') | Out-Null
        Copy-Item (Join-Path $working 'libbz2.lib') (Join-Path $prefix 'lib/libbz2.lib') -Force
        Copy-Item (Join-Path $working 'bzlib.h') (Join-Path $prefix 'include/bzlib.h') -Force
    }
}
function Install-CoreDependencies {
    foreach ($configuration in @('Release', 'Debug')) {
        $sourceRoot = Join-Path $Repo 'ThirdParty'
        Build-CMakeDependency 'zlib' (Join-Path $sourceRoot 'zlib') $configuration @(
            '-DZLIB_BUILD_SHARED=OFF', '-DZLIB_BUILD_STATIC=ON', '-DZLIB_BUILD_TESTING=OFF', '-DZLIB_BUILD_EXAMPLES=OFF')
        Build-CMakeDependency 'lz4' (Join-Path $sourceRoot 'LZ4/build/cmake') $configuration @(
            '-DBUILD_SHARED_LIBS=OFF', '-DLZ4_BUILD_CLI=OFF', '-DLZ4_BUILD_LEGACY_LZ4C=OFF')
        Build-CMakeDependency 'zstd' (Join-Path $sourceRoot 'Zstd/build/cmake') $configuration @(
            '-DZSTD_BUILD_SHARED=OFF', '-DZSTD_BUILD_STATIC=ON', '-DZSTD_BUILD_PROGRAMS=OFF', '-DZSTD_BUILD_TESTS=OFF')
        Install-BZip2 $configuration
    }
}
function Get-CMakeCacheArgs {
    # One source of truth: CMake finds the actual installed archive names for
    # every library and maps Debug/Release without preset-specific hardcoding.
    if (!(Test-Path -LiteralPath $InstallRoot -PathType Container)) {
        throw "Compression installation not found: $InstallRoot. Run Setup.ps1 without -SkipDependencies."
    }
    return @('-DSIR_COMPRESSION_ROOT=' + $InstallRoot)
}

try {
    if (-not $env:OS -or $env:OS -ne 'Windows_NT') { throw 'Setup.ps1 targets Windows; use Setup.sh on Linux' }
    if ($Test) { $Build = $true }
    if ($Arch -eq 'Win32' -and $Preset -match '^(windows-msvc|windows-clang-cl|vs2022|vs2026|package-windows)$') {
        throw "Preset $Preset targets x64; select a -win32 preset."
    }
    if ($Arch -eq 'x64' -and $Preset -match '^(windows-msvc-win32|windows-clang-cl-win32|vs2022-win32|vs2026-win32)') {
        throw "Preset $Preset targets Win32; pass -Arch Win32."
    }
    Ensure-Tool 'git.exe' 'Git.Git'
    Ensure-Tool 'ninja.exe' 'Ninja-build.Ninja'
    $cmake = Ensure-CMake
    Enable-VSDevEnvironment
    Initialize-Submodules
    if (!$SkipDependencies) { Install-CoreDependencies }
    if (!$NoConfigure) {
        $args = @('--preset', $Preset, '-S', $Repo)
        if ((Test-Path (Join-Path $InstallRoot 'Release')) -or $DryRun) {
            $args += Get-CMakeCacheArgs
        } elseif ($SkipDependencies) {
            Write-Info "No bootstrap installation at $InstallRoot; using system/custom dependency discovery."
        }
        Invoke-Checked 'cmake.exe' $args
        if ($Build) { Invoke-Checked 'cmake.exe' @('--build', '--preset', $Preset) }
        if ($Test) { Invoke-Checked 'ctest.exe' @('--preset', $Preset, '--output-on-failure') }
    }
    Write-Info "Bootstrap operations finished. Profile=$ModuleProfile, Arch=$Arch, Preset=$Preset, Build=$Build, Test=$Test"
} catch {
    Write-Error $_
    exit 1
}
