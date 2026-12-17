@echo off
setlocal
cd /d "%~dp0"
set "NAME=Tone Lab One.vst3"
set "SRC=%CD%\%NAME%"
if not exist "%SRC%\Contents\x86_64-win\Tone Lab One.vst3" set "SRC=%CD%\build\ToneLab_artefacts\Release\VST3\%NAME%"
set "ROOT=%LOCALAPPDATA%\Programs\Common\VST3"
set "BACKUP=%LOCALAPPDATA%\Tone Lab\Backups\%RANDOM%-%RANDOM%"
if not exist "%SRC%\Contents\x86_64-win\Tone Lab One.vst3" goto fail
if not exist "%ROOT%" mkdir "%ROOT%"
if exist "%ROOT%\%NAME%" (
 mkdir "%BACKUP%" || goto fail
 move "%ROOT%\%NAME%" "%BACKUP%\" || goto fail
)
robocopy "%SRC%" "%ROOT%\%NAME%" /E /R:1 /W:1
if errorlevel 8 goto fail
echo Installed. Rescan VST3 in your DAW. Folder:
echo %ROOT%
pause
exit /b 0
:fail
echo Install failed. Close the DAW, extract the ZIP and try again. Check %BACKUP% for a previous copy.
pause
exit /b 1
