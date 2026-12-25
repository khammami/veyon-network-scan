@echo off
rem Installs the Network scan add-on into Veyon on this PC.
rem Right-click this file and choose "Run as administrator".
rem Another Veyon folder can be given as the first argument.
setlocal
set "BUILT_FOR=@VEYON_VERSION@"
set "VEYON=%~1"
if "%VEYON%"=="" set "VEYON=%ProgramFiles%\Veyon"
set "CLI=%VEYON%\veyon-cli.exe"
set "ADDON=%VEYON%\plugins\networkscan.dll"
set "RESTART="

fltmc >nul 2>&1
if not "%errorlevel%"=="0" (
	echo Please right-click install.cmd and choose "Run as administrator".
	goto failed
)
if not exist "%CLI%" (
	echo Veyon was not found in "%VEYON%". Install Veyon %BUILT_FOR% first.
	goto failed
)
set "INSTALLED="
for /f "usebackq delims=" %%v in (`powershell -NoProfile -Command "(Get-Item -LiteralPath $env:CLI).VersionInfo.ProductVersion"`) do set "INSTALLED=%%v"
if not "%INSTALLED%"=="%BUILT_FOR%" (
	echo This download is for Veyon %BUILT_FOR%, but Veyon %INSTALLED% is installed.
	echo Get the file for Veyon %INSTALLED% from https://github.com/khammami/veyon-network-scan/releases
	goto failed
)

rem when upgrading, the running Veyon service keeps the old file open
if exist "%ADDON%" (
	sc query VeyonService | findstr /c:"RUNNING" >nul && set "RESTART=1"
)
if defined RESTART net stop VeyonService >nul
set "TRIES=0"
:trycopy
copy /y "%~dp0networkscan.dll" "%ADDON%" >nul 2>&1
set "COPIED=%errorlevel%"
rem Veyon's processes take a moment to end after the service has stopped
if not "%COPIED%"=="0" if %TRIES% lss 15 (
	set /a TRIES+=1
	ping -n 2 127.0.0.1 >nul
	goto trycopy
)
if defined RESTART net start VeyonService >nul
if not "%COPIED%"=="0" (
	echo Could not copy the add-on. Close Veyon Master and Veyon Configurator, then try again.
	echo Programs which have it open:
	tasklist /m networkscan.dll
	goto failed
)

"%CLI%" networkscan help
if not "%errorlevel%"=="0" (
	echo Veyon does not load the add-on. See "If something is wrong" in README.md.
	goto failed
)
echo.
echo Installed. To finish, follow "Install on the teacher PC" in README.md.
if not defined NOPAUSE pause
exit /b 0

:failed
if not defined NOPAUSE pause
exit /b 1
