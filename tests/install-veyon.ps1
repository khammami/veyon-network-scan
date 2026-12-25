# Installs a Veyon release from GitHub on a throw-away Windows machine, after checking the SHA-256
# of its installer.
param(
	[Parameter(Mandatory)] [string] $Version,
	[Parameter(Mandatory)] [string] $Sha256
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$name = "veyon-$Version.0-win64-setup.exe"
$setup = Join-Path ([IO.Path]::GetTempPath()) $name
Invoke-WebRequest -Uri "https://github.com/veyon/veyon/releases/download/v$Version/$name" -OutFile $setup `
	-MaximumRetryCount 3 -RetryIntervalSec 5
$actual = (Get-FileHash $setup -Algorithm SHA256).Hash
if ($actual -ne $Sha256) { throw "$name has SHA-256 $actual instead of $Sha256" }

# silently, without the input device driver which needs a restart
$process = Start-Process -FilePath $setup -ArgumentList '/S', '/NoInterception' -PassThru -Wait
if ($process.ExitCode -ne 0) { throw "The Veyon installer failed with exit code $($process.ExitCode)" }
if (-not (Test-Path (Join-Path $env:ProgramFiles 'Veyon\veyon-cli.exe'))) { throw 'Veyon was not installed' }
Write-Host "Installed Veyon $Version"
