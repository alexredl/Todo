@echo off
REM Builds Todo.exe from src\ using the Visual Studio 2022 C++ toolchain (x64, Release).
REM Usage: build.bat          -> release build
REM        build.bat debug    -> debug build (with symbols, no optimization)
REM        build.bat clean    -> remove build artifacts
setlocal

set "ROOT=%~dp0"
set "SRC=%ROOT%src"
set "OBJ=%ROOT%build"
set "OUT=%ROOT%Todo.exe"

if /i "%~1"=="clean" (
    if exist "%OBJ%" rmdir /s /q "%OBJ%"
    echo Cleaned.
    exit /b 0
)

REM --- locate Visual Studio and set up the x64 build environment ---
if defined VCINSTALLDIR goto :envready
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo ERROR: vswhere.exe not found. Is Visual Studio 2022 installed?
    exit /b 1
)
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH (
    echo ERROR: No Visual Studio installation with C++ tools found.
    exit /b 1
)
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
:envready

REM --- build flags ---
if /i "%~1"=="debug" (
    set "CFLAGS=/Od /Zi /MTd /D_DEBUG"
    set "LFLAGS=/DEBUG"
) else (
    set "CFLAGS=/O2 /MT /DNDEBUG"
    set "LFLAGS=/OPT:REF /OPT:ICF"
)

if not exist "%OBJ%" mkdir "%OBJ%"

REM --- resources (run from root so "icons\..." paths resolve) ---
pushd "%ROOT%"
rc /nologo /I "%SRC%" /fo "%OBJ%\resources.res" "%SRC%\resources.rc" || goto :fail

REM --- compile + link ---
cl /nologo /std:c++17 /EHsc /W3 /utf-8 /DUNICODE /D_UNICODE %CFLAGS% ^
   /Fo"%OBJ%\\" /Fd"%OBJ%\\" ^
   "%SRC%\main.cpp" "%OBJ%\resources.res" ^
   /Fe"%OUT%" ^
   /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED %LFLAGS% ^
   user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib comdlg32.lib dwmapi.lib uxtheme.lib gdiplus.lib || goto :fail
popd

echo.
echo Build succeeded: %OUT%
exit /b 0

:fail
popd
REM linking fails if Todo.exe is running (file locked) -> clean up intermediates
tasklist /fi "imagename eq Todo.exe" 2>nul | find /i "Todo.exe" >nul
if not errorlevel 1 (
    if exist "%OBJ%" rmdir /s /q "%OBJ%"
    echo.
    echo Todo.exe is running and could not be overwritten. Close it and build again.
    echo Removed build folder.
)
echo.
echo BUILD FAILED
exit /b 1
