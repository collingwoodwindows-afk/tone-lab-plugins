@echo off
rem Copies the freshly built MKG plugins into the VST3 folder. Close Ableton first.
tasklist /FI "IMAGENAME eq Ableton Live 11 Suite.exe" | find /I "Ableton" >nul
if %errorlevel%==0 (
  echo Ableton is still open - save your set, close Ableton, then run this again.
  pause
  exit /b 1
)
set DEST=C:\Program Files\Common Files\VST3\MKGEE
if not exist "%DEST%" mkdir "%DEST%"
for /d %%D in ("%~dp0build\*_artefacts\Release\VST3\*.vst3") do (
  xcopy /E /I /Y /Q "%%D" "%DEST%\%%~nxD" >nul
  echo installed %%~nxD
)
echo.
echo Done. Open Ableton - your set will load the new versions.
pause
