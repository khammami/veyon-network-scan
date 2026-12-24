@echo off
rem Removes the Network scan add-on from Veyon on this PC.
rem Right-click this file and choose "Run as administrator".
rem Another Veyon folder can be given as the first argument.
setlocal
set "VEYON=%~1"
if "%VEYON%"=="" set "VEYON=%ProgramFiles%\Veyon"
set "CLI=%VEYON%\veyon-cli.exe"
set "ADDON=%VEYON%\plugins\networkscan.dll"
set "RESTART="

fltmc >nul 2>&1
if not "%errorlevel%"=="0" (
	echo Please right-click uninstall.cmd and choose "Run as administrator".
	goto failed
)
if not exist "%ADDON%" (
	echo The add-on is not installed in "%VEYON%".
	goto done
)

rem if Veyon Master uses the network scan, go back to the built-in computer list first
"%CLI%" config get NetworkObjectDirectory/Plugin 2>nul | findstr /i "f647be9a" >nul && "%CLI%" networkscan disable

sc query VeyonService | findstr /c:"RUNNING" >nul && set "RESTART=1"
if defined RESTART net stop VeyonService >nul
del "%ADDON%"
if defined RESTART net start VeyonService >nul
if exist "%ADDON%" (
	echo Could not delete the add-on. Close Veyon Master and Veyon Configurator, then try again.
	goto failed
)
echo Removed.

:done
if not defined NOPAUSE pause
exit /b 0

:failed
if not defined NOPAUSE pause
exit /b 1
