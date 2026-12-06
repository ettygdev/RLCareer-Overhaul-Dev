@echo off
setlocal
if "%~1"=="" exit /b 2
cd /d "%~dp0"
if not exist ".build" mkdir ".build"
if not exist "bin" mkdir "bin"
cl /nologo /utf-8 /std:c++20 /W4 /EHsc /O2 /MT /DNOMINMAX /LD /I"%~1\include" /Fo.build\ "src\native-titles.cpp" /link /OUT:"bin\rlcnativetitles.dll" /IMPLIB:".build\rlcnativetitles.lib" "%~1\lib\pluginsdk.lib" user32.lib xinput.lib
exit /b %errorlevel%
