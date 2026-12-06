@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "RLC_BMSDK=C:\Users\virgi\Documents\Codex\2026-11-22\v-rifier-le-statut-open-source\work\BakkesModSDK-camera"
call "%~dp0build-career-session.cmd" "%RLC_BMSDK%"
if errorlevel 1 exit /b 1
call "%~dp0build-camera.cmd" "%RLC_BMSDK%"
if errorlevel 1 exit /b 1
call "%~dp0build-native-titles.cmd" "%RLC_BMSDK%"
if errorlevel 1 exit /b 1
call "%~dp0build-native-ranked.cmd" "%RLC_BMSDK%"
exit /b %errorlevel%
