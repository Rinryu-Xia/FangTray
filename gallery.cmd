@echo off
cd /d "%~dp0"
g++ -std=c++17 -DUNICODE -D_UNICODE -municode -mconsole -Os -s -static -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -Wl,--gc-sections gallery.cpp -lgdiplus -lgdi32 -lshell32 -lcomctl32 -ldwmapi -lcfgmgr32 -lole32 -lhid -ladvapi32 -o gallery.exe
if errorlevel 1 exit /b 1
gallery.exe %*
exit /b %errorlevel%
