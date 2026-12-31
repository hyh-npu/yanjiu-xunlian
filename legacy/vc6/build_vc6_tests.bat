@echo off
rem Optional unit tests for the VC6 console build.
setlocal
if "%VC6DIR%"=="" set VC6DIR=C:\Program Files\Microsoft Visual Studio
set PATH=%VC6DIR%\VC98\BIN;%VC6DIR%\Common\MSDev98\BIN;%PATH%
set INCLUDE=%VC6DIR%\VC98\ATL\INCLUDE;%VC6DIR%\VC98\INCLUDE;%VC6DIR%\VC98\MFC\INCLUDE
set LIB=%VC6DIR%\VC98\LIB;%VC6DIR%\VC98\MFC\LIB
pushd "%~dp0"
if not exist build\bin mkdir build\bin
set CFLAGS=/nologo /W3 /GX /O2 /MD /D WIN32 /D NDEBUG /D _CONSOLE /D _MBCS /Iinclude
cl %CFLAGS% /Febuild\bin\mil1553_tests.exe tests\test_core.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
cl %CFLAGS% /Febuild\bin\mch_api_tests.exe tests\test_mch.cpp build\lib\mil1553_core.lib ws2_32.lib
if errorlevel 1 goto fail
echo Tests built: build\bin\mil1553_tests.exe and build\bin\mch_api_tests.exe
popd
exit /b 0
:fail
echo Test build failed.
popd
exit /b 1
