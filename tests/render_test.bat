@echo off
rem Tells whether the Release build still renders what it has to. See "Render test" in docs\ARCHITECTURE.md.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0..\framework\tools\render_test.ps1" ^
    -Program "%~dp0..\build\bin\release\GITechDemo_Release.exe" -References "%~dp0references" ^
    -Options "-camera-position -740 440 -90 -camera-look-at 600 700 -30 -light-direction -0.65 -0.45 -0.1" %*
set result=%errorlevel%
if not defined CI pause
exit /b %result%
