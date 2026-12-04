@echo off
rem ============================================================
rem  Naowa Run  (Nai-wa / milk frog endless runner)  -  build
rem  Needs only a C compiler:
rem    A) Visual Studio (any 2019/2022/2026 with C++ tools)
rem    B) MinGW gcc in PATH
rem  The MSVC path below sets INCLUDE/LIB by hand so it works
rem  even when vcvars/reg.exe is unavailable.
rem ============================================================
setlocal enabledelayedexpansion

set "SRC=%~dp0naowa_run.c"
set "OUT=%~dp0naowa.exe"
set "SDKROOT=%ProgramFiles(x86)%\Windows Kits\10"

rem ---------- 1) locate Visual Studio ----------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
)

rem ---------- 2) newest MSVC toolset ----------
set "MSVC="
if defined VSPATH (
    for /f "delims=" %%i in ('dir /b /ad /on "%VSPATH%\VC\Tools\MSVC" 2^>nul') do set "MSVCV=%%i"
    if defined MSVCV set "MSVC=%VSPATH%\VC\Tools\MSVC\!MSVCV!"
)

rem ---------- 3) newest Windows SDK ----------
set "SDKV="
if exist "%SDKROOT%\Include" (
    for /f "delims=" %%i in ('dir /b /ad /on "%SDKROOT%\Include" 2^>nul') do set "SDKV=%%i"
)

rem ---------- 4) build ----------
if defined MSVC if defined SDKV (
    set "PATH=%MSVC%\bin\Hostx64\x64;%PATH%"
    set "INCLUDE=%MSVC%\include;%SDKROOT%\Include\%SDKV%\ucrt;%SDKROOT%\Include\%SDKV%\um;%SDKROOT%\Include\%SDKV%\shared;%SDKROOT%\Include\%SDKV%\winrt"
    set "LIB=%MSVC%\lib\x64;%SDKROOT%\Lib\%SDKV%\ucrt\x64;%SDKROOT%\Lib\%SDKV%\um\x64"
    echo [*] MSVC !MSVCV!  /  SDK %SDKV%
    cl /nologo /O2 /utf-8 /W3 /Fe:"%OUT%" "%SRC%"
    if not errorlevel 1 goto :ok
    echo [x] MSVC build failed
)

rem ---------- 5) fallback: gcc ----------
echo [*] trying gcc ...
where gcc >nul 2>&1
if not errorlevel 1 (
    gcc -O2 -o "%OUT%" "%SRC%"
    if not errorlevel 1 goto :ok
    echo [x] gcc build failed
)

rem ---------- 6) fallback: tcc ----------
rem  NOTE: the 64-bit TinyCC has a register-allocation bug that corrupts
rem  calls with several computed float arguments (the art would look broken).
rem  MSVC / gcc / 32-bit tcc are fine.  Use this fallback knowingly.
echo [*] trying tcc ...
where tcc >nul 2>&1
if not errorlevel 1 (
    tcc -O2 -o "%OUT%" "%SRC%"
    if not errorlevel 1 goto :ok
    echo [x] tcc build failed
)

echo [x] no usable C compiler found.
echo     install Visual Studio C++ workload, MinGW gcc, or put TinyCC in PATH.
exit /b 1

:ok
del /q "%~dp0*.obj" >nul 2>&1
echo.
echo [ok] %OUT%
echo.
echo    naowa.exe             play
echo    naowa.exe --demo      watch the bot play
echo    naowa.exe --shots out dump 4 screenshot bmp files
echo    naowa.exe --256       force 256-colour mode (old terminals)
echo.
