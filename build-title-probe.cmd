@echo off
setlocal
if "%~1"=="" exit /b 2
cd /d "%~dp0"
if not exist ".build" mkdir ".build"
if not exist "bin" mkdir "bin"
cl /nologo /std:c++20 /EHsc /O2 /MT /DNOMINMAX /LD /I"%~1\include" /Fo.build\ "src\title-probe.cpp" /link /OUT:"bin\rlctitleprobe.dll" /IMPLIB:".build\rlctitleprobe.lib" "%~1\lib\pluginsdk.lib"
exit /b %errorlevel%
