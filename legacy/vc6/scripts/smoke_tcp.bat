@echo off
rem Run the five-node TCP simulation for a few seconds and collect logs.
cd /d c:\1553
if not exist logs mkdir logs
if exist logs\bc.log del /q logs\bc.log
if exist logs\mfd.log del /q logs\mfd.log
if exist logs\adc.log del /q logs\adc.log
if exist logs\ins.log del /q logs\ins.log
if exist logs\mc.log del /q logs\mc.log
if exist logs\sim_bus.log del /q logs\sim_bus.log
if exist logs\status.txt del /q logs\status.txt

start "sim_bus" /B build\bin\sim_bus.exe --port 55553 > logs\sim_bus.log 2>&1
ping -n 2 127.0.0.1 >nul
start "adc" /B build\bin\adc_node.exe --bus-port 55553 > logs\adc.log 2>&1
start "ins" /B build\bin\ins_node.exe --bus-port 55553 > logs\ins.log 2>&1
start "mc"  /B build\bin\mc_node.exe  --bus-port 55553 > logs\mc.log 2>&1
ping -n 2 127.0.0.1 >nul
start "mfd" /B build\bin\mfd_node.exe --serial-mode tcp --serial-port 55554 > logs\mfd.log 2>&1
ping -n 2 127.0.0.1 >nul
start "bc"  /B build\bin\bc_node.exe  --bus-port 55553 --serial-mode tcp --serial-port 55554 > logs\bc.log 2>&1
ping -n 7 127.0.0.1 >nul

taskkill /F /IM bc_node.exe >nul 2>&1
taskkill /F /IM mfd_node.exe >nul 2>&1
taskkill /F /IM adc_node.exe >nul 2>&1
taskkill /F /IM ins_node.exe >nul 2>&1
taskkill /F /IM mc_node.exe >nul 2>&1
taskkill /F /IM sim_bus.exe >nul 2>&1

echo smoke finished > logs\status.txt
echo logs are in c:\1553\logs
