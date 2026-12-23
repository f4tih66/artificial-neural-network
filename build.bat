@echo off
rem ======================================================================
rem  BIL3027 YSA Projesi - derleme betigi
rem  VS Code'da: Ctrl+Shift+B  (veya F5 ile derle + calistir)
rem
rem  Bilgisayarda hangi C++ derleyicisi varsa onu kullanir:
rem    1) Visual Studio / Build Tools (MSVC, cl.exe)
rem    2) MinGW-w64 (g++)  -> PATH'te olmali
rem  Zorlamak icin:  build.bat msvc   veya   build.bat gcc
rem  Hata ayiklama (breakpoint) icin optimizasyonsuz:  build.bat debug [msvc|gcc]
rem ======================================================================
setlocal
cd /d "%~dp0"
if not exist build mkdir build

set "OPT=/O2"
set "GOPT=-O2"
if /i "%~1"=="debug" (
  set "OPT=/Od"
  set "GOPT=-O0"
  shift
)

if /i "%~1"=="gcc"  goto :gcc
if /i "%~1"=="msvc" goto :msvc

rem --- Otomatik secim -----------------------------------------------------
where cl >nul 2>&1 && goto :msvc_ready
call :find_vs
if defined VSDIR goto :msvc
where g++ >nul 2>&1 && goto :gcc
goto :no_compiler

rem --- MSVC -----------------------------------------------------------------
:msvc
where cl >nul 2>&1 && goto :msvc_ready
call :find_vs
if not defined VSDIR goto :no_compiler
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
:msvc_ready
echo [MSVC] derleniyor...
cl /nologo %OPT% /Zi /EHsc /utf-8 /std:c++17 /W3 /DUNICODE /D_UNICODE ^
   src\main.cpp src\Network.cpp src\Process.cpp ^
   /Fo:build\ /Fd:build\ /Fe:build\YSA.exe ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED
if errorlevel 1 goto :fail
goto :ok

rem --- MinGW g++ ------------------------------------------------------------
:gcc
where g++ >nul 2>&1 || goto :no_compiler
echo [MinGW g++] derleniyor...
set "RESOBJ="
where windres >nul 2>&1 && windres res\app.rc -O coff -o build\app_res.o && set "RESOBJ=build\app_res.o"
g++ -std=c++17 %GOPT% -g -Wall -DUNICODE -D_UNICODE ^
    src\main.cpp src\Network.cpp src\Process.cpp %RESOBJ% ^
    -o build\YSA.exe ^
    -mwindows -lcomctl32 -lcomdlg32 -lgdi32 -luser32 ^
    -static -static-libgcc -static-libstdc++
if errorlevel 1 goto :fail
goto :ok

rem --- Yardimcilar ----------------------------------------------------------
:find_vs
set "VSDIR="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 0
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
exit /b 0

:no_compiler
echo.
echo *** C++ derleyicisi bulunamadi ***
echo Asagidakilerden birini kurun:
echo   - Visual Studio (Desktop development with C++)  veya
echo   - MinGW-w64 (g++) ve bin klasorunu PATH'e ekleyin
exit /b 1

:fail
echo.
echo *** DERLEME HATASI ***
exit /b 1

:ok
echo.
echo Derleme basarili: build\YSA.exe
exit /b 0
