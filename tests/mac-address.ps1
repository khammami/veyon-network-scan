# Checks the add-on's MAC address lookup on Windows with the default gateway, which is in the
# neighbour table of every networked PC, against what Windows itself shows. Run after build.ps1.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$work = Join-Path $PSScriptRoot '..\build\windows'
$build = (Get-ChildItem (Join-Path $work 'plugin-veyon*') -Directory | Select-Object -First 1).FullName
$env:PATH = "$(Join-Path $work 'Qt\Tools\mingw1310_64\bin');$env:PATH"
& (Join-Path $work 'venv\Scripts\cmake.exe') --build $build --target mac-address
if ($LASTEXITCODE -ne 0) { throw 'Building mac-address failed' }

# run it with the Qt and C++ libraries Veyon ships, as the add-on does
$env:PATH = "$env:ProgramFiles\Veyon;$env:PATH"

$gateway = (Get-NetRoute -DestinationPrefix '0.0.0.0/0' | Sort-Object RouteMetric | Select-Object -First 1).NextHop
$neighbor = Get-NetNeighbor -IPAddress $gateway -AddressFamily IPv4 | Select-Object -First 1
$expected = $neighbor.LinkLayerAddress -replace '-', ':'
$found = (& (Join-Path $build 'mac-address.exe') $gateway | Out-String).Trim()
Write-Host "Gateway $gateway ($($neighbor.State)): Windows says $expected, the add-on says $found"
if ($found -ne $expected) { throw 'FAILED: the MAC address lookup disagrees with Windows' }
Write-Host 'PASSED'
