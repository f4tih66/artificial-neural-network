@echo off
rem Derler ve programi calistirir (VS Code: Tasks: Run Task -> Derle ve Calistir)
cd /d "%~dp0"
call "%~dp0build.bat" %1
if errorlevel 1 exit /b 1
start "" "build\YSA.exe"
