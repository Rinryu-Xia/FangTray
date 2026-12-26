@echo off
setlocal
cd /d "%~dp0"
call build.cmd
if errorlevel 1 exit /b 1
call test.cmd
if errorlevel 1 exit /b 1
call gallery.cmd --all
exit /b %errorlevel%
