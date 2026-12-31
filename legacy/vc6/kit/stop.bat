@echo off
rem Stop ONLY the node processes started by run.bat (tracked by PID and exe path).
rem Never kills processes by image name.
setlocal EnableExtensions
set "BASE=%~dp0"
set "CSCRIPT=%SystemRoot%\System32\cscript.exe"
if not exist "%CSCRIPT%" goto no_cscript
if not exist "%BASE%kit_ctl.vbs" goto no_helper
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" stop
if errorlevel 1 goto warn
endlocal
exit /b 0

:warn
echo WARNING: some tracked nodes could not be stopped; see messages above.
endlocal
exit /b 1

:no_cscript
echo ERROR: %CSCRIPT% not found. Windows Script Host is required.
endlocal
exit /b 1

:no_helper
echo ERROR: kit_ctl.vbs not found next to stop.bat.
endlocal
exit /b 1
