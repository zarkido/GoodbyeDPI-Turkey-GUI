@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
title GoodByDpi - Single EXE Builder

echo ==============================================
echo   GoodByDpi - Windows x64 Release build
echo ==============================================
echo.

set "MSBUILD="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "delims=" %%I in ('"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" 2^>nul') do if not defined MSBUILD set "MSBUILD=%%I"
)
if not defined MSBUILD (
    for /f "delims=" %%I in ('where msbuild.exe 2^>nul') do if not defined MSBUILD set "MSBUILD=%%I"
)
if not defined MSBUILD if exist "%ProgramFiles%\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"
if not defined MSBUILD if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
if not defined MSBUILD if exist "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
if not defined MSBUILD goto missing_msbuild

echo [1/2] Compiler found. Building the app...
"%MSBUILD%" "%~dp0GoodByDpi_App\GoodByDpi_App\GoodByDpi_App.sln" /m /t:Rebuild /restore /p:Configuration=Release /p:Platform=x64
if errorlevel 1 goto build_failed

echo.
echo [2/2] Creating the single EXE package...
where py.exe >nul 2>nul
if not errorlevel 1 (
    py -3 "%~dp0scripts\build_single_exe.py"
) else (
    where python.exe >nul 2>nul
    if errorlevel 1 goto missing_python
    python "%~dp0scripts\build_single_exe.py"
)
if errorlevel 1 goto build_failed

echo.
echo BUILD COMPLETE
echo Single file: %~dp0GoodByDpi.exe
echo The packager rejects this EXE if it contains the profile path or user name of the build computer.
echo.
pause
exit /b 0

:missing_msbuild
echo ERROR: The Visual Studio C++ compiler (MSBuild) was not found.
echo Install Visual Studio 2022 or newer with the "Desktop development with C++" workload.
echo The Windows 10/11 SDK and Windows App SDK 1.6 components are also required.
echo After the installation, double-click this file again.
echo.
pause
exit /b 1

:missing_python
echo ERROR: Python 3 was not found. The single EXE packager uses Python 3.
echo Install Python 3, add it to PATH, then double-click this file again.
echo.
pause
exit /b 1

:build_failed
echo.
echo BUILD FAILED. Check the error lines above.
echo Source files were not changed; an earlier EXE in the project folder may be out of date.
echo.
pause
exit /b 1
