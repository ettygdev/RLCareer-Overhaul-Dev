@echo off
setlocal
"%LOCALAPPDATA%\Programs\RL Career Hub\RLCareer-Overhaul.exe" --session-test
if errorlevel 1 pause
