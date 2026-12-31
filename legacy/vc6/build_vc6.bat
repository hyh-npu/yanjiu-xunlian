@echo off
rem Build the C++98/Win32 VC6 simulation core and console node programs.
rem Run this from a "Visual C++ 6.0 Command Prompt" on Windows XP (or from
rem a Windows shell that has version 6.0 cl.exe/lib.exe/link.exe on PATH).
setlocal
if "%VC6DIR%"=="" set VC6DIR=C:\Program Files\Microsoft Visual Studio
set PATH=%VC6DIR%\VC98\BIN;%VC6DIR%\Common\MSDev98\BIN;%PATH%
set INCLUDE=%VC6DIR%\VC98\ATL\INCLUDE;%VC6DIR%\VC98\INCLUDE;%VC6DIR%\VC98\MFC\INCLUDE
set LIB=%VC6DIR%\VC98\LIB;%VC6DIR%\VC98\MFC\LIB
pushd "%~dp0"

if not exist build\obj mkdir build\obj
if not exist build\lib mkdir build\lib
if not exist build\bin mkdir build\bin

set CFLAGS=/nologo /W3 /GX /O2 /MD /D WIN32 /D NDEBUG /D _CONSOLE /D _MBCS /Iinclude

echo [1/3] compiling mil1553_core...
cl %CFLAGS% /c src\compat.cpp src\words.cpp src\data.cpp src\serial_frame.cpp src\tcp.cpp src\serial_port.cpp src\win32_serial_port.cpp src\sim_bus.cpp src\mch_sim.cpp src\app_support.cpp /Fobuild\obj\
if errorlevel 1 goto fail

echo [2/3] creating static library...
lib /nologo /out:build\lib\mil1553_core.lib build\obj\compat.obj build\obj\words.obj build\obj\data.obj build\obj\serial_frame.obj build\obj\tcp.obj build\obj\serial_port.obj build\obj\win32_serial_port.obj build\obj\sim_bus.obj build\obj\mch_sim.obj build\obj\app_support.obj
if errorlevel 1 goto fail

echo [3/3] linking console node programs...
cl %CFLAGS% /Febuild\bin\sim_bus.exe apps\sim_bus_main.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
cl %CFLAGS% /Febuild\bin\adc_node.exe apps\adc_node_main.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
cl %CFLAGS% /Febuild\bin\ins_node.exe apps\ins_node_main.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
cl %CFLAGS% /Febuild\bin\mc_node.exe apps\mc_node_main.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
cl %CFLAGS% /Febuild\bin\bc_node.exe apps\bc_node_main.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
cl %CFLAGS% /Febuild\bin\mfd_node.exe apps\mfd_node_main.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail

echo Building MFC views...
cl /nologo /W3 /GX /O2 /MD /DWIN32 /D_WINDOWS /D_MBCS /D_AFXDLL /Iinclude /Febuild\bin\nav_view.exe apps\nav_view.cpp /link /subsystem:windows
if errorlevel 1 goto fail
echo Build complete: build\bin
popd
exit /b 0

:fail
echo Build failed.
popd
exit /b 1
