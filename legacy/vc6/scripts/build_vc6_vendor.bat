@echo off
rem Compile/link check against the real Excalibur MCH SDK (no board runtime test).
rem Requires C:\sdk to contain Proto_mch.h, Error_mch.h, error_devio.h,
rem flags_mch.h, mchms.lib and mchms.dll copied from the ExcCD M4K SDK.
setlocal
cd /d "%~dp0.."
if "%VC6DIR%"=="" set VC6DIR=C:\Program Files\Microsoft Visual Studio
set PATH=%VC6DIR%\VC98\BIN;%VC6DIR%\Common\MSDev98\BIN;%PATH%
set INCLUDE=%VC6DIR%\VC98\ATL\INCLUDE;%VC6DIR%\VC98\INCLUDE;%VC6DIR%\VC98\MFC\INCLUDE
set LIB=%VC6DIR%\VC98\LIB;%VC6DIR%\VC98\MFC\LIB

if not exist vendor\lib mkdir vendor\lib
if not exist vendor\bin mkdir vendor\bin

if not exist vendor\obj mkdir vendor\obj
cl /nologo /W3 /GX /O2 /MD /DWIN32 /DNDEBUG /D_CONSOLE /D_MBCS /DMIL1553_USE_VENDOR_MCH /Iinclude /Ic:\sdk /c src\compat.cpp src\words.cpp src\data.cpp src\serial_frame.cpp src\tcp.cpp src\serial_port.cpp src\win32_serial_port.cpp src\sim_bus.cpp src\app_support.cpp /Fovendor\obj\
if errorlevel 1 goto fail
lib /nologo /out:vendor\lib\mil1553_core_vendor.lib vendor\obj\compat.obj vendor\obj\words.obj vendor\obj\data.obj vendor\obj\serial_frame.obj vendor\obj\tcp.obj vendor\obj\serial_port.obj vendor\obj\win32_serial_port.obj vendor\obj\sim_bus.obj vendor\obj\app_support.obj
if errorlevel 1 goto fail

set VFLAGS=/nologo /W3 /GX /O2 /MD /DWIN32 /DNDEBUG /D_CONSOLE /D_MBCS /DMIL1553_USE_VENDOR_MCH /Iinclude /Ic:\sdk
cl %VFLAGS% /Fovendor\obj\ /Fevendor\bin\adc_vendor.exe apps\adc_node_main.cpp vendor\lib\mil1553_core_vendor.lib c:\sdk\mchms.lib ws2_32.lib
if errorlevel 1 goto fail
cl %VFLAGS% /Fovendor\obj\ /Fevendor\bin\ins_vendor.exe apps\ins_node_main.cpp vendor\lib\mil1553_core_vendor.lib c:\sdk\mchms.lib ws2_32.lib
if errorlevel 1 goto fail
cl %VFLAGS% /Fovendor\obj\ /Fevendor\bin\mc_vendor.exe apps\mc_node_main.cpp vendor\lib\mil1553_core_vendor.lib c:\sdk\mchms.lib ws2_32.lib
if errorlevel 1 goto fail
cl %VFLAGS% /Fovendor\obj\ /Fevendor\bin\bc_vendor.exe apps\bc_node_main.cpp vendor\lib\mil1553_core_vendor.lib c:\sdk\mchms.lib ws2_32.lib
if errorlevel 1 goto fail
echo Vendor SDK compile/link check complete: vendor\bin\*_vendor.exe
exit /b 0
:fail
echo Vendor SDK compile/link check failed.
exit /b 1
