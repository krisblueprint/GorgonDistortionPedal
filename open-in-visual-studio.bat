@echo off
setlocal
cd /d "%~dp0"

set "CMAKE=cmake"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`) do set "CMAKE=%%i"
)
"%CMAKE%" --version >nul 2>&1
if errorlevel 1 (
  echo CMake niet gevonden. Voeg in de Visual Studio Installer
  echo "C++ CMake tools for Windows" toe en start dit bestand opnieuw.
  goto fout
)

echo Solution maken, de eerste keer wordt JUCE gedownload...
"%CMAKE%" -S . -B build -A x64
if errorlevel 1 goto fout

rem Nieuwere versies maken een .slnx in plaats van een .sln
if exist "build\Gorgon.slnx" (
  start "" "build\Gorgon.slnx"
  exit /b 0
)
if exist "build\Gorgon.sln" (
  start "" "build\Gorgon.sln"
  exit /b 0
)
echo Geen solution gevonden in de map build.

:fout
echo.
echo Dit is mislukt. Kopieer de foutmelding hierboven.
pause
exit /b 1
