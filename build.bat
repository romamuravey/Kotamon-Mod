@echo off
setlocal
cd /d "%~dp0"

set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
    )
)

if not defined VCVARS (
    echo [ERROR] Visual Studio C++ x64 build tools not found!
    echo Install Visual Studio with "Desktop development with C++" workload, or run from x64 Native Tools Command Prompt.
    exit /b 1
)

call "%VCVARS%" >nul
if errorlevel 1 (
    echo [ERROR] Failed to initialize MSVC x64 environment.
    exit /b 1
)

if not exist "build" mkdir "build"
if not exist "build\obj" mkdir "build\obj"

echo === Building KotamonMod.dll (Release x64) ===
cl /nologo /std:c++20 /O2 /MT /W3 /utf-8 /DUNICODE /D_UNICODE /EHsc /LD ^
   /Fo"build\obj\\" ^
   /Fe"build\KotamonMod.dll" ^
   "src\mod\dllmain.cpp" ^
   /link /OPT:REF /OPT:ICF user32.lib gdi32.lib comctl32.lib kernel32.lib
if errorlevel 1 (
    echo [ERROR] KotamonMod.dll build failed!
    exit /b 1
)

echo === Building KotamonLauncher.exe (Release x64) ===
cl /nologo /std:c++20 /O2 /MT /W3 /utf-8 /DUNICODE /D_UNICODE /EHsc ^
   /Fo"build\obj\\" ^
   /Fe"build\KotamonLauncher.exe" ^
   "src\launcher\main.cpp" ^
   /link /OPT:REF /OPT:ICF kernel32.lib user32.lib
if errorlevel 1 (
    echo [ERROR] KotamonLauncher.exe build failed!
    exit /b 1
)

echo.
echo === BUILD SUCCESS ===
dir "build\KotamonMod.dll" "build\KotamonLauncher.exe"
endlocal
