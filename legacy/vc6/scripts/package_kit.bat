@echo off
setlocal
pushd "%~dp0.."
if not exist build\kit mkdir build\kit
for %%F in (sim_bus adc_node ins_node mc_node bc_node mfd_node nav_view mil1553_tests mch_api_tests) do (
    copy /y build\bin\%%F.exe build\kit\ >nul
    if errorlevel 1 goto fail
)
copy /y kit\*.* build\kit\ >nul
if errorlevel 1 goto fail
echo Course kit ready in build\kit
popd
exit /b 0
:fail
echo Build the simulation and tests before packaging.
popd
exit /b 1
