@echo off
rem Start the five-node simulation with a real Win32 COM serial path.
rem Create a virtual pair first (for example COM10 <-> COM11 with com0com),
rem or edit the two port numbers below. The 1553 side remains simulated.
setlocal
pushd "%~dp0"
set BC_COM=%~1
set MFD_COM=%~2
if "%BC_COM%"=="" set BC_COM=COM10
if "%MFD_COM%"=="" set MFD_COM=COM11
start "sim_bus" build\bin\sim_bus.exe --port 55553
ping -n 2 127.0.0.1 >nul
start "ADC RT1" build\bin\adc_node.exe --bus-port 55553
start "INS RT2" build\bin\ins_node.exe --bus-port 55553
start "MC RT3" build\bin\mc_node.exe --bus-port 55553
ping -n 2 127.0.0.1 >nul
start "MFD" build\bin\mfd_node.exe --serial-mode com --com-port %MFD_COM% --baud 115200
ping -n 2 127.0.0.1 >nul
start "BC" build\bin\bc_node.exe --bus-port 55553 --serial-mode com --com-port %BC_COM% --baud 115200
popd
endlocal
