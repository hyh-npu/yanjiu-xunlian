@echo off
rem Serial-path smoke: QEMU/guest COM1 <-> COM2 (or com0com COM10/COM11).
cd /d c:\1553
if not exist logs mkdir logs
if exist logs\com_bc.log del /q logs\com_bc.log
if exist logs\com_mfd.log del /q logs\com_mfd.log
if exist logs\com_status.txt del /q logs\com_status.txt

start "sim_bus" /B build\bin\sim_bus.exe --port 55553 > logs\sim_bus.log 2>&1
ping -n 2 127.0.0.1 >nul
start "adc" /B build\bin\adc_node.exe --bus-port 55553 > logs\adc.log 2>&1
start "ins" /B build\bin\ins_node.exe --bus-port 55553 > logs\ins.log 2>&1
start "mc"  /B build\bin\mc_node.exe  --bus-port 55553 > logs\mc.log 2>&1
ping -n 2 127.0.0.1 >nul
start "mfd" /B build\bin\mfd_node.exe --serial-mode com --com-port COM2 --baud 115200 > logs\com_mfd.log 2>&1
ping -n 2 127.0.0.1 >nul
start "bc"  /B build\bin\bc_node.exe --bus-port 55553 --serial-mode com --com-port COM1 --baud 115200 > logs\com_bc.log 2>&1
ping -n 8 127.0.0.1 >nul

taskkill /F /IM bc_node.exe >nul 2>&1
taskkill /F /IM mfd_node.exe >nul 2>&1
taskkill /F /IM adc_node.exe >nul 2>&1
taskkill /F /IM ins_node.exe >nul 2>&1
taskkill /F /IM mc_node.exe >nul 2>&1
taskkill /F /IM sim_bus.exe >nul 2>&1

echo com smoke finished > logs\com_status.txt
echo logs are in c:\1553\logs
