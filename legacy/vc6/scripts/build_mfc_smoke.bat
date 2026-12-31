@echo off
rem Build a minimal MFC frame window with VC6. Run after build_vc6.bat/source copy.
cd /d c:\1553
if "%VC6DIR%"=="" set VC6DIR=C:\Program Files\Microsoft Visual Studio
set PATH=%VC6DIR%\VC98\BIN;%VC6DIR%\Common\MSDev98\BIN;%PATH%
set INCLUDE=%VC6DIR%\VC98\ATL\INCLUDE;%VC6DIR%\VC98\INCLUDE;%VC6DIR%\VC98\MFC\INCLUDE
set LIB=%VC6DIR%\VC98\LIB;%VC6DIR%\VC98\MFC\LIB
if not exist build\bin mkdir build\bin
if not exist build\obj mkdir build\obj
set CFLAGS=/nologo /W3 /GX /O2 /MD /D WIN32 /D _WINDOWS /D _MBCS /D _AFXDLL /Iinclude
cl %CFLAGS% /c tests\mfc_smoke.cpp /Fobuild\obj\mfc_smoke.obj
if errorlevel 1 goto fail
link /nologo /subsystem:windows /machine:I386 /out:build\bin\mfc_smoke.exe build\obj\mfc_smoke.obj mfc42.lib
if errorlevel 1 goto fail
echo MFC smoke window built: build\bin\mfc_smoke.exe
exit /b 0
:fail
echo MFC smoke build failed.
exit /b 1
