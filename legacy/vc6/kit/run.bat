@echo off
rem MIL-STD-1553 five-role run package (Windows XP cmd compatible).
rem Usage: run.bat [all^|adc^|ins^|mc^|bc^|mfd]
rem all = start every node; a role name = skip that role so it can be replaced.
rem The XP exe files must be placed flat in the same directory as this script.
setlocal EnableExtensions
set "BASE=%~dp0"
set "MODE=all"
if not "%~1"=="" set "MODE=%~1"
if not "%~2"=="" goto usage

if /i "%MODE%"=="all" goto mode_ok
if /i "%MODE%"=="adc" goto mode_ok
if /i "%MODE%"=="ins" goto mode_ok
if /i "%MODE%"=="mc" goto mode_ok
if /i "%MODE%"=="bc" goto mode_ok
if /i "%MODE%"=="mfd" goto mode_ok
goto usage

:usage
echo Usage: run.bat [all^|adc^|ins^|mc^|bc^|mfd]
echo   all (default): start sim_bus and all five roles
echo   role name: start everything except that role
endlocal
exit /b 2

:mode_ok
set "SKIP_NAME=none"
set "SKIP_ADC=0"
set "SKIP_INS=0"
set "SKIP_MC=0"
set "SKIP_BC=0"
set "SKIP_MFD=0"
if /i "%MODE%"=="all" goto mode_ready
set "SKIP_NAME=%MODE%"
if /i "%MODE%"=="adc" set "SKIP_ADC=1"
if /i "%MODE%"=="ins" set "SKIP_INS=1"
if /i "%MODE%"=="mc" set "SKIP_MC=1"
if /i "%MODE%"=="bc" set "SKIP_BC=1"
if /i "%MODE%"=="mfd" set "SKIP_MFD=1"

:mode_ready
set "BUS_PORT=55553"
set "SERIAL_PORT=55554"
set "CSCRIPT=%SystemRoot%\System32\cscript.exe"
if not exist "%CSCRIPT%" goto no_cscript
if not exist "%BASE%kit_ctl.vbs" goto no_helper

set "MISSING="
call :need "%BASE%sim_bus.exe"
if "%SKIP_ADC%"=="0" call :need "%BASE%adc_node.exe"
if "%SKIP_INS%"=="0" call :need "%BASE%ins_node.exe"
if "%SKIP_MC%"=="0" call :need "%BASE%mc_node.exe"
if "%SKIP_MFD%"=="0" call :need "%BASE%mfd_node.exe"
if "%SKIP_BC%"=="0" call :need "%BASE%bc_node.exe"
if defined MISSING goto missing

echo Checking TCP ports...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" checkport %BUS_PORT%
if errorlevel 1 goto port_fail
if "%SKIP_MFD%"=="1" goto ports_ok
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" checkport %SERIAL_PORT%
if errorlevel 1 goto port_fail

:ports_ok
if "%SKIP_MFD%"=="1" echo MFD skipped: start your MFD listening on TCP 127.0.0.1:%SERIAL_PORT% (port not checked).
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" begin
if errorlevel 1 goto begin_fail

echo Starting sim_bus on 127.0.0.1:%BUS_PORT% ...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%sim_bus.exe" --port %BUS_PORT%
if errorlevel 1 goto run_fail
ping -n 2 127.0.0.1 >nul

if "%SKIP_ADC%"=="1" goto start_ins
echo Starting adc_node ...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%adc_node.exe" --bus-host 127.0.0.1 --bus-port %BUS_PORT%
if errorlevel 1 goto run_fail
:start_ins
if "%SKIP_INS%"=="1" goto start_mc
echo Starting ins_node ...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%ins_node.exe" --bus-host 127.0.0.1 --bus-port %BUS_PORT%
if errorlevel 1 goto run_fail
:start_mc
if "%SKIP_MC%"=="1" goto start_mfd
echo Starting mc_node ...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%mc_node.exe" --bus-host 127.0.0.1 --bus-port %BUS_PORT%
if errorlevel 1 goto run_fail
:start_mfd
if "%SKIP_MFD%"=="1" goto start_bc
echo Starting mfd_node ...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%mfd_node.exe" --serial-mode tcp --serial-bind 127.0.0.1 --serial-port %SERIAL_PORT%
if errorlevel 1 goto run_fail
:start_bc
ping -n 2 127.0.0.1 >nul
if "%SKIP_BC%"=="1" goto started
echo Starting bc_node ...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%bc_node.exe" --bus-host 127.0.0.1 --bus-port %BUS_PORT% --serial-mode tcp --serial-host 127.0.0.1 --serial-port %SERIAL_PORT%
if errorlevel 1 goto run_fail

:started
echo.
if "%SKIP_NAME%"=="none" echo All six nodes were started.
if not "%SKIP_NAME%"=="none" echo Started all nodes except role: %SKIP_NAME%
if /i "%SKIP_NAME%"=="adc" echo Start your own ADC (RT1, bus 127.0.0.1:%BUS_PORT%, subaddress 1, 10 words) in another window.
if /i "%SKIP_NAME%"=="ins" echo Start your own INS (RT2, bus 127.0.0.1:%BUS_PORT%, subaddress 1, 12 words) in another window.
if /i "%SKIP_NAME%"=="mc" echo Start your own MC (RT3, bus 127.0.0.1:%BUS_PORT%, subaddress 1, 6 words) in another window.
if /i "%SKIP_NAME%"=="mfd" echo Start your own MFD listening on TCP 127.0.0.1:%SERIAL_PORT% before BC gives up (about 10 seconds).
if /i "%SKIP_NAME%"=="bc" echo Start your own BC connecting to bus 127.0.0.1:%BUS_PORT% and MFD 127.0.0.1:%SERIAL_PORT%.
echo.
if not exist "%BASE%nav_view.exe" goto no_view
for %%R in (ADC INS MC BC MFD) do (
    if /i not "%MODE%"=="%%R" (
        "%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" start "%BASE%nav_view.exe" %%R
        if errorlevel 1 goto run_fail
    )
)
:no_view
echo Use stop.bat to close this simulation.
endlocal
exit /b 0

:need
if exist "%~1" exit /b 0
echo   missing: %~nx1
set "MISSING=1"
exit /b 0

:missing
echo ERROR: required exe file(s) missing next to run.bat. Nothing was started.
endlocal
exit /b 1

:no_cscript
echo ERROR: %CSCRIPT% not found. Windows Script Host is required.
endlocal
exit /b 1

:no_helper
echo ERROR: kit_ctl.vbs not found next to run.bat. Nothing was started.
endlocal
exit /b 1

:port_fail
echo ERROR: port check failed. Nothing was started by this run.
endlocal
exit /b 1

:begin_fail
echo ERROR: startup aborted; no new nodes were started by this run.
endlocal
exit /b 1

:run_fail
echo ERROR: startup failed. Stopping only the nodes started by this run...
"%CSCRIPT%" //nologo "%BASE%kit_ctl.vbs" stop
endlocal
exit /b 1

:stop_warn
echo WARNING: some tracked nodes could not be stopped. Run stop.bat and check Task Manager.
endlocal
exit /b 1
