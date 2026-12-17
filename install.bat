@echo off
cd /d "%~dp0"
set "NAME=Tone Lab One.vst3"
set "SRC=build\ToneLab_artefacts\Release\VST3\%NAME%"
set "DEST=%LOCALAPPDATA%\Programs\Common\VST3\%NAME%"
if not exist "%SRC%" exit /b 1
if exist "%DEST%" move "%DEST%" "%DEST%.%RANDOM%.bak" || exit /b 1
xcopy "%SRC%" "%DEST%\" /E /I /Y
