if "%VC6DIR%"=="" set VC6DIR=C:\Program Files\Microsoft Visual Studio
set PATH=%VC6DIR%\VC98\BIN;%VC6DIR%\Common\MSDev98\BIN;%PATH%
set INCLUDE=%VC6DIR%\VC98\ATL\INCLUDE;%VC6DIR%\VC98\INCLUDE;%VC6DIR%\VC98\MFC\INCLUDE
set LIB=%VC6DIR%\VC98\LIB
ver
cl /GX /MD probe.cpp mchms.lib
if errorlevel 1 exit /b 1
echo CASE init
probe.exe init
echo exit=%errorlevel%
echo CASE bc
probe.exe bc
echo exit=%errorlevel%
echo CASE rt
probe.exe rt
echo exit=%errorlevel%
echo CASE pair
probe.exe 
echo exit=%errorlevel%
