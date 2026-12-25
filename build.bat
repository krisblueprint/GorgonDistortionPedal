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

echo Voorbereiden, de eerste keer wordt JUCE gedownload...
"%CMAKE%" -S . -B build -A x64
if errorlevel 1 goto fout

echo Bouwen...
"%CMAKE%" --build build --config Release --target Gorgon_VST3 --parallel
if errorlevel 1 goto fout

set "PLUGIN=%~dp0build\Gorgon_artefacts\Release\VST3\Gorgon.vst3"
echo.
echo Klaar: %PLUGIN%
xcopy /e /i /y /q "%PLUGIN%" "%CommonProgramFiles%\VST3\Gorgon.vst3" >nul 2>&1
if errorlevel 1 (
  echo Kopieren naar "%CommonProgramFiles%\VST3" lukte niet.
  echo Sluit je DAW en start build.bat als administrator, of kopieer de map Gorgon.vst3 zelf.
) else (
  echo Geinstalleerd in "%CommonProgramFiles%\VST3". Laat je DAW opnieuw scannen.
)
pause
exit /b 0

:fout
echo.
echo Het bouwen is mislukt. Kopieer de foutmelding hierboven.
pause
exit /b 1
