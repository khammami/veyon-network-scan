<#
.SYNOPSIS
Builds the Network scan add-on for the Veyon installed on this PC and packs it as a .zip.

.DESCRIPTION
Needs 64-bit Windows with Veyon installed, plus git and Python 3. The first run downloads what
Veyon was built with: the same Qt version and its MinGW compiler (with aqtinstall), CMake, Ninja,
QCA and the Veyon sources for their headers. Everything goes into build\windows.

Needed after a Veyon upgrade: the add-on only fits the Veyon version it was built for.

.EXAMPLE
powershell -ExecutionPolicy Bypass -File build.ps1
#>
[CmdletBinding()]
param(
	[string] $VeyonDir = (Join-Path $env:ProgramFiles 'Veyon'),
	[string] $WorkDir = (Join-Path $PSScriptRoot 'build\windows')
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$qcaVersion = '2.3.12'		# the one Veyon ships
# aqtinstall 3.3.0 does not find Qt 6.11 and later yet: use a fixed commit of its development branch
$aqtCommit = '4c759852b1108cc801d8e24979136b895b5155d4'

function Invoke-Tool([string] $Program, [string[]] $Arguments) {
	& $Program @Arguments
	if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE" }
}

function ConvertTo-CMakePath([string] $Path) {
	$Path -replace '\\', '/'
}

$cli = Join-Path $VeyonDir 'veyon-cli.exe'
if (-not (Test-Path $cli)) {
	throw "Veyon was not found in '$VeyonDir'. Install it from veyon.io first, or pass -VeyonDir."
}
$veyonVersion = (Get-Item $cli).VersionInfo.ProductVersion
$qtVersion = ((Get-Item (Join-Path $VeyonDir 'Qt6Core.dll')).VersionInfo.FileVersion -split '\.')[0..2] -join '.'
$addonVersion = (Select-String -Path (Join-Path $PSScriptRoot 'CMakeLists.txt') `
	-Pattern '^project\(veyon-network-scan VERSION ([0-9.]+)').Matches[0].Groups[1].Value
Write-Host "Installed Veyon $veyonVersion, which uses Qt $qtVersion"

New-Item -ItemType Directory -Force $WorkDir | Out-Null
$WorkDir = (Resolve-Path $WorkDir).Path

# build tools, kept apart from anything else on this PC
$venv = Join-Path $WorkDir 'venv'
$python = Join-Path $venv 'Scripts\python.exe'
if (-not (Test-Path $python)) {
	$launcher = Get-Command python, py -ErrorAction SilentlyContinue | Select-Object -First 1
	if (-not $launcher) { throw 'Python 3 is needed: install it from python.org.' }
	Invoke-Tool $launcher.Source @('-m', 'venv', $venv)
}
Invoke-Tool $python @('-m', 'pip', 'install', '--quiet', '--disable-pip-version-check',
	"git+https://github.com/miurahr/aqtinstall.git@$aqtCommit", 'cmake==3.31.*', 'ninja==1.13.*')

$qtRoot = Join-Path $WorkDir 'Qt'
$qt = Join-Path $qtRoot "$qtVersion\mingw_64"
$mingw = Join-Path $qtRoot 'Tools\mingw1310_64'
if (-not (Test-Path (Join-Path $qt 'lib\cmake\Qt6Core5Compat'))) {
	Write-Host "Downloading Qt $qtVersion..."
	Invoke-Tool $python @('-m', 'aqt', 'install-qt', 'windows', 'desktop', $qtVersion, 'win64_mingw',
		'--archives', 'qtbase', '--modules', 'qt5compat', '--outputdir', $qtRoot)
}
if (-not (Test-Path (Join-Path $mingw 'bin\g++.exe'))) {
	Write-Host 'Downloading the MinGW compiler...'
	Invoke-Tool $python @('-m', 'aqt', 'install-tool', 'windows', 'desktop', 'tools_mingw1310',
		'--outputdir', $qtRoot)
}
$env:PATH = "$(Join-Path $mingw 'bin');$(Join-Path $venv 'Scripts');$env:PATH"

$cmakeOptions = @('-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
	"-DCMAKE_C_COMPILER=$(ConvertTo-CMakePath (Join-Path $mingw 'bin\gcc.exe'))",
	"-DCMAKE_CXX_COMPILER=$(ConvertTo-CMakePath (Join-Path $mingw 'bin\g++.exe'))")

# QCA: Veyon's headers include it, and Veyon ships the DLL without headers
$qca = Join-Path $WorkDir "qca-$qcaVersion-qt$qtVersion"
if (-not (Test-Path (Join-Path $qca 'lib\libqca-qt6.dll.a'))) {
	$qcaSource = Join-Path $WorkDir "qca-$qcaVersion-source"
	$qcaBuild = "$qca-build"
	if (-not (Test-Path (Join-Path $qcaSource 'CMakeLists.txt'))) {
		Invoke-Tool git @('-c', 'advice.detachedHead=false', 'clone', '--quiet', '--depth', '1',
			'--branch', "v$qcaVersion", 'https://github.com/KDE/qca.git', $qcaSource)
	}
	Write-Host "Building QCA $qcaVersion..."
	Invoke-Tool cmake (@('-S', $qcaSource, '-B', $qcaBuild) + $cmakeOptions + @(
		'-DBUILD_WITH_QT6=ON', '-DBUILD_TESTS=OFF', '-DBUILD_TOOLS=OFF', '-DBUILD_PLUGINS=none',
		"-DCMAKE_PREFIX_PATH=$(ConvertTo-CMakePath $qt)",
		"-DCMAKE_INSTALL_PREFIX=$(ConvertTo-CMakePath $qca)"))
	Invoke-Tool cmake @('--build', $qcaBuild)
	Invoke-Tool cmake @('--install', $qcaBuild)
}

$veyonSource = Join-Path $WorkDir "veyon-$veyonVersion-source"
if (-not (Test-Path (Join-Path $veyonSource 'core\src\VeyonCore.h'))) {
	Write-Host "Downloading the Veyon $veyonVersion sources (for their headers)..."
	Invoke-Tool git @('-c', 'advice.detachedHead=false', 'clone', '--quiet', '--depth', '1',
		'--branch', "v$veyonVersion", 'https://github.com/veyon/veyon.git', $veyonSource)
}

$build = Join-Path $WorkDir "plugin-veyon$veyonVersion"
if (Test-Path $build) { Remove-Item -Recurse -Force $build }
Invoke-Tool cmake (@('-S', $PSScriptRoot, '-B', $build) + $cmakeOptions + @(
	"-DVEYON_SOURCE_DIR=$(ConvertTo-CMakePath $veyonSource)",
	"-DVEYON_VERSION=$veyonVersion",
	"-DVEYON_CORE_LIBRARY=$(ConvertTo-CMakePath (Join-Path $VeyonDir 'veyon-core.dll'))",
	"-DCMAKE_PREFIX_PATH=$(ConvertTo-CMakePath $qt);$(ConvertTo-CMakePath $qca)"))
Invoke-Tool cmake @('--build', $build)

$dll = Join-Path $build 'networkscan.dll'
Invoke-Tool (Join-Path $mingw 'bin\strip.exe') @('--strip-unneeded', $dll)

# every DLL the add-on needs has to come with Veyon or Windows, using the same C runtime as Veyon
$imports = @(& (Join-Path $mingw 'bin\objdump.exe') -p $dll |
	Select-String '^\s*DLL Name: (\S+)' | ForEach-Object { $_.Matches[0].Groups[1].Value })
Write-Host "networkscan.dll uses: $($imports -join ', ')"
$missing = @($imports | Where-Object {
	-not (Test-Path (Join-Path $VeyonDir $_)) -and -not (Test-Path (Join-Path $env:SystemRoot "System32\$_"))
})
if ($missing.Count) { throw "networkscan.dll needs DLLs which neither Veyon nor Windows has: $missing" }
if ($imports -match '^(api-ms-win-crt-|ucrtbase)') {
	throw 'networkscan.dll was built against another C runtime than Veyon (msvcrt).'
}

$package = Join-Path $WorkDir 'package'
if (Test-Path $package) { Remove-Item -Recurse -Force $package }
New-Item -ItemType Directory $package | Out-Null
Copy-Item $dll, (Join-Path $PSScriptRoot 'README.md'), (Join-Path $PSScriptRoot 'LICENSE') $package
foreach ($script in 'install.cmd', 'uninstall.cmd') {
	(Get-Content (Join-Path $PSScriptRoot "windows\$script")) -replace '@VEYON_VERSION@', $veyonVersion |
		Set-Content -Encoding Ascii (Join-Path $package $script)
}
$zip = Join-Path $PSScriptRoot "veyon-network-scan_${addonVersion}_veyon${veyonVersion}_windows-x64.zip"
Compress-Archive -Path (Join-Path $package '*') -DestinationPath $zip -Force

Write-Host ''
Write-Host "Built $zip"
Write-Host 'Unpack it, then right-click install.cmd and choose "Run as administrator".'
