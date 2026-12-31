@echo off
cd /d %TEMP%
mkdir mchprobe
cd mchprobe
copy /y a:\*.* .
call build.bat >result.log 2>&1
copy /y result.log a:\
