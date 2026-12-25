# End-to-end test of the Windows package: installs the add-on with its install.cmd, runs a real
# Veyon Server on this PC, and checks that "veyon-cli networkscan scan" and Veyon Master find it and
# name it. Then removes the add-on with uninstall.cmd.
#
# Only for a throw-away machine such as a CI runner: it changes the Veyon keys and configuration.
# Usage, as administrator, with CI=true: tests\smoke.ps1 -Zip veyon-network-scan_<...>.zip
param([Parameter(Mandatory)] [string] $Zip)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:CI -ne 'true') {
	throw 'This test changes the Veyon set-up of this computer. Run it only on a throw-away machine, with CI=true.'
}

$veyon = Join-Path $env:ProgramFiles 'Veyon'
$cli = Join-Path $veyon 'veyon-cli.exe'
$addon = Join-Path $veyon 'plugins\networkscan.dll'
$hostName = [Net.Dns]::GetHostName()	# the name a Veyon Server reports
$name = [regex]::Escape($hostName)

function Invoke-Cli {
	$output = & $cli @args 2>&1 | Out-String
	Write-Host $output.TrimEnd()
	if ($LASTEXITCODE -ne 0) { throw "veyon-cli $args failed with exit code $LASTEXITCODE" }
	$output
}

function Stop-Veyon {
	Stop-Service VeyonService -Force -ErrorAction SilentlyContinue
	# The processes of a stopped service take a moment to end, and ending one which is already on its
	# way out can fail with "Access is denied". What counts is that they are all gone in the end.
	for ($i = 0; ; $i++) {
		$processes = @(Get-Process veyon-server, veyon-master, veyon-worker -ErrorAction SilentlyContinue)
		if (-not $processes) { return }
		if ($i -eq 30) { throw "Veyon is still running: $($processes.ProcessName -join ', ')" }
		$processes | Stop-Process -Force -ErrorAction SilentlyContinue
		Start-Sleep 1
	}
}

$package = Join-Path ([IO.Path]::GetTempPath()) 'veyon-network-scan-package'
if (Test-Path $package) { Remove-Item -Recurse -Force $package }
Expand-Archive -Path $Zip -DestinationPath $package
$env:NOPAUSE = '1'

try {
	# the installer may have started the Veyon service; this test runs its own server
	Stop-Veyon

	Write-Host '== Creating a key and switching to key file authentication'
	Invoke-Cli authkeys create smoke | Out-Null
	Invoke-Cli config set Authentication/Method 1 | Out-Null
	# a server which needs no desktop to capture
	Invoke-Cli config set VncServer/Plugin 'f626f759-7691-45c0-bd4a-37171d98d219' | Out-Null

	Write-Host "== Starting a Veyon Server on this PC, $hostName"
	# started before the add-on is installed: the lab PCs do not have it either
	Start-Process (Join-Path $veyon 'veyon-server.exe') | Out-Null
	$listening = $false
	for ($i = 0; $i -lt 60 -and -not $listening; $i++) {
		Start-Sleep 1
		$listening = [bool] (Get-NetTCPConnection -LocalPort 11100 -State Listen -ErrorAction SilentlyContinue)
	}
	if (-not $listening) { throw 'The Veyon Server did not open its port' }

	Write-Host '== Installing the add-on'
	& (Join-Path $package 'install.cmd')
	if ($LASTEXITCODE -ne 0) { throw 'install.cmd failed' }

	Write-Host '== Scanning'
	$output = Invoke-Cli networkscan scan 127.0.0.1
	if ($output -notmatch "\|\s*$name\s*\|\s*127\.0\.0\.1\s*\|.*\|\s*found\s*\|") {
		throw 'FAILED: the scan did not find and name this PC'
	}

	Write-Host '== Veyon Master with the network scan'
	Invoke-Cli config set NetworkScan/Subnets 127.0.0.1 | Out-Null
	Invoke-Cli networkscan enable | Out-Null
	Invoke-Cli networkscan forget all | Out-Null
	Start-Process (Join-Path $veyon 'veyon-master.exe') | Out-Null
	$listed = $false
	for ($i = 0; $i -lt 30 -and -not $listed; $i++) {
		Start-Sleep 2
		$list = & $cli networkscan list 2>&1 | Out-String
		$listed = $list -match "\|\s*$name\s*\|\s*127\.0\.0\.1\s*\|"
	}
	Write-Host $list.TrimEnd()
	if (-not $listed) { throw 'FAILED: Veyon Master did not list this PC' }

	Write-Host '== Installing again, with the Veyon service running'
	Stop-Veyon
	Start-Service VeyonService
	& (Join-Path $package 'install.cmd')
	if ($LASTEXITCODE -ne 0) { throw 'install.cmd failed the second time' }
	if ((Get-Service VeyonService).Status -ne 'Running') { throw 'FAILED: the Veyon service was not started again' }

	Write-Host '== Removing the add-on'
	& (Join-Path $package 'uninstall.cmd')
	if ($LASTEXITCODE -ne 0) { throw 'uninstall.cmd failed' }
	if (Test-Path $addon) { throw 'FAILED: the add-on is still there' }
	$directory = Invoke-Cli config get NetworkObjectDirectory/Plugin
	if ($directory -notmatch '14bacaaa') { throw 'FAILED: the built-in computer list was not restored' }

	Write-Host 'PASSED'
}
catch {
	Write-Host '--- Veyon processes, and who has the add-on open'
	Get-Process veyon* -ErrorAction SilentlyContinue | Format-Table Id, ProcessName, SessionId | Out-Host
	tasklist /m networkscan.dll | Out-Host
	Write-Host '--- Veyon logs'
	Get-ChildItem $env:TEMP, "$env:SystemRoot\Temp" -Filter 'Veyon*.log' -ErrorAction SilentlyContinue | ForEach-Object {
		Write-Host "--- $($_.FullName)"
		Get-Content $_.FullName -Tail 40
	}
	throw
}
finally {
	Stop-Veyon
}
