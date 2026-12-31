@echo off
rem Start the five-node simulation with the TCP serial link.
rem Requires build_vc6.bat to have produced build\bin first.
setlocal
pushd "%~dp0"
start "sim_bus" build\bin\sim_bus.exe --port 55553
ping -n 2 127.0.0.1 >nul
start "ADC RT1" build\bin\adc_node.exe --bus-port 55553
start "INS RT2" build\bin\ins_node.exe --bus-port 55553
start "MC RT3" build\bin\mc_node.exe --bus-port 55553
ping -n 2 127.0.0.1 >nul
start "MFD" build\bin\mfd_node.exe --serial-mode tcp --serial-port 55554
ping -n 2 127.0.0.1 >nul
start "BC" build\bin\bc_node.exe --bus-port 55553 --serial-mode tcp --serial-port 55554
popd
endlocal
