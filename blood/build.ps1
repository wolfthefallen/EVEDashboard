<#
.SYNOPSIS
Checks, tests and builds the Blood app into one exe with nothing beside it.

.DESCRIPTION
Runs blood check, lint, test and build, then opens the finished exe and refuses it if it needs a
DLL that Windows does not ship or if it would open a console window.

Everything it makes goes into blood\.build, except Blood's own cache. Blood refuses a cache inside
the checkout, so that lives where BLOOD_CACHE_DIR says, or in %LOCALAPPDATA%\blood\cache.

The finished exe replaces blood\.build\EVEDashboard.exe only after it passed. The one before stays beside
it as EVEDashboard.previous.exe, also when it is running: quit it from its icon and start the new one.

.PARAMETER BuildOnly
Skips check, lint and test. For quick tries; the full run is the gate.

.PARAMETER To
A folder inside blood\.build for the exe, to try something beside the usual one.
#>
param([switch]$BuildOnly, [string]$To = '')

$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$out = Join-Path $here '.build'
$place = Join-Path $out $To
$final = Join-Path $place 'EVEDashboard.exe'
$exe = Join-Path $out 'new\EVEDashboard.exe'
New-Item -ItemType Directory -Force $place, (Split-Path $exe) | Out-Null

function Find-Blood {
    $local = Join-Path $here '..\tools\blood\bin\blood.exe'
    if (Test-Path $local) { return (Resolve-Path $local).Path }
    $found = Get-Command blood -ErrorAction SilentlyContinue
    if ($found) { return $found.Source }
    throw 'Blood was not found in tools\blood or on PATH. Install 0.0.28 from https://github.com/anomalyco/blood/releases.'
}

function Find-Msvc {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'The MSVC Build Tools are not installed.' }
    $root = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $root) { throw 'The MSVC Build Tools have no C++ x64 toolset.' }
    $version = (Get-Content (Join-Path $root 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -Raw).Trim()
    Join-Path $root "VC\Tools\MSVC\$version\lib\x64"
}

function Find-Sdk {
    $root = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots').KitsRoot10
    $version = Get-ChildItem (Join-Path $root 'Lib') -Directory |
        Where-Object { Test-Path (Join-Path $_.FullName 'um\x64\kernel32.Lib') } |
        Sort-Object { [version]$_.Name } | Select-Object -Last 1
    if (-not $version) { throw 'The Windows SDK has no x64 libraries.' }
    $version.FullName
}

function Invoke-Step([string]$name, [string[]]$arguments) {
    Write-Host "== $name"
    & $blood @arguments
    if ($LASTEXITCODE -ne 0) { throw "$name failed with exit code $LASTEXITCODE." }
}

# The version is written twice: for the app itself, and for the exe's properties in Explorer.
$inApp = [regex]::Match((Get-Content (Join-Path $here 'app\main.blood') -Raw), 'const VERSION: str = "([^"]+)"').Groups[1].Value
$inExe = [regex]::Match((Get-Content (Join-Path $here 'app\package.blood') -Raw), 'version: "([^"]+)"').Groups[1].Value
if (-not $inApp -or $inApp -ne $inExe) { throw "app\main.blood says version '$inApp' and app\package.blood '$inExe'. They must be the same." }

$blood = Find-Blood
$msvc = Find-Msvc
$sdk = Find-Sdk

# Clang asks for the DLL versions of the compiler runtime by name. LIB is searched first, so a folder
# with the built-in versions under those names makes the exe stand alone. The C library itself stays
# the one that is part of Windows.
$shim = Join-Path $out 'lib'
New-Item -ItemType Directory -Force $shim | Out-Null
Copy-Item (Join-Path $msvc 'libcmt.lib') (Join-Path $shim 'msvcrt.lib') -Force
Copy-Item (Join-Path $msvc 'libvcruntime.lib') (Join-Path $shim 'vcruntime.lib') -Force
Copy-Item (Join-Path $sdk 'ucrt\x64\ucrt.lib') (Join-Path $shim 'libucrt.lib') -Force

# Blood unpacks its native libraries with the first tar on PATH. Git's tar cannot open a zip, Windows' can.
$oldPath = $env:PATH
$oldLib = $env:LIB
Push-Location $here
try {
    $env:PATH = "$env:SystemRoot\System32;$env:PATH"
    $env:LIB = @($shim, $msvc, (Join-Path $sdk 'ucrt\x64'), (Join-Path $sdk 'um\x64')) -join ';'
    if (-not $BuildOnly) {
        Invoke-Step 'check' @('check')
        Invoke-Step 'lint' @('lint')
        Invoke-Step 'test' @('test')
    }
    Invoke-Step 'build' @('build', 'evedashboard.main', '-o', $exe)
}
finally {
    $env:LIB = $oldLib
    $env:PATH = $oldPath
    Pop-Location
}

# Read the finished exe itself: the import list and the subsystem are what decide whether it runs on
# a PC with nothing installed.
$readobj = @((Get-Command llvm-readobj -ErrorAction SilentlyContinue).Source, "$env:ProgramFiles\LLVM\bin\llvm-readobj.exe") |
    Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $readobj) { throw 'llvm-readobj was not found; install LLVM.' }
$facts = & $readobj --file-headers --coff-imports $exe
if ($LASTEXITCODE -ne 0) { throw 'llvm-readobj could not read the exe.' }
$dlls = $facts | Select-String '^\s+Name: (.+\.(dll|drv))$' | ForEach-Object { $_.Matches[0].Groups[1].Value } | Sort-Object -Unique
if (-not $dlls) { throw 'No imports were found in the exe, so the DLL check proved nothing.' }
$foreign = $dlls | Where-Object { $_ -notmatch '^api-ms-win-' -and -not (Test-Path (Join-Path $env:SystemRoot "System32\$_")) }
$runtime = $dlls | Where-Object { $_ -match '^(vcruntime|msvcp|ucrtbased|concrt)' }
if ($foreign -or $runtime) { throw "The exe needs DLLs that Windows does not ship: $(@($foreign) + @($runtime) -join ', ')" }
if (-not ($facts | Select-String 'IMAGE_SUBSYSTEM_WINDOWS_GUI')) { throw 'The exe would open a console window.' }

# Windows does not let a running exe be replaced, but it does let it be renamed.
$previous = Join-Path $place 'EVEDashboard.previous.exe'
if (Test-Path $final) {
    if (Test-Path $previous) {
        try { Remove-Item $previous -Force }
        catch {
            # The one before is still running too. It keeps its place and the newer one goes under a name of its own.
            $previous = Join-Path $place "EVEDashboard.previous-$(Get-Date -Format yyyyMMddHHmmss).exe"
        }
    }
    Move-Item $final $previous
}
Move-Item $exe $final
$exe = $final

Write-Host "== done: $exe ($([math]::Round((Get-Item $exe).Length / 1MB, 1)) MB)"
Write-Host "   Windows DLLs used: $($dlls -join ', ')"
