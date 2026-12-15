@echo off
rem === Dino T-Rex Run 建置脚本 (MSVC) ===
setlocal
set "VCDIR=C:\Program Files\Microsoft Visual Studio\18\Community"
if not exist "%VCDIR%\VC\Auxiliary\Build\vcvarsall.bat" (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do set "VCDIR=%%i"
)
call "%VCDIR%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
if errorlevel 1 ( echo [ERROR] vcvarsall failed & exit /b 1 )

cd /d "%~dp0"
if not exist build mkdir build

cl /nologo /utf-8 /O2 /W3 /D_CRT_SECURE_NO_WARNINGS ^
   /Fobuild\ /Febuild\dino.exe ^
   src\*.c /link user32.lib gdi32.lib winmm.lib
if errorlevel 1 ( echo [ERROR] build failed & exit /b 1 )
echo.
echo [OK] build\dino.exe
endlocal
