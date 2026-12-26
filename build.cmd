@echo off
cd /d "%~dp0"
windres app.rc -O coff -o app.o
if errorlevel 1 exit /b 1
g++ -std=c++17 -DUNICODE -D_UNICODE -municode -mwindows -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wl,--dynamicbase,--nxcompat,--high-entropy-va,--no-insert-timestamp -Os -s -static -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -Wl,--gc-sections main.cpp -lgdiplus -lgdi32 -lshell32 -lcomctl32 -ldwmapi -lcfgmgr32 -lole32 -lhid -ladvapi32 app.o -o ViperBattery.exe
exit /b %errorlevel%
