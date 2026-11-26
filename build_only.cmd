@echo off
setlocal
call "D:\work\_tools\msvc\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=D:\work\_tools\ninja_new\bin;%PATH%
set TMP=D:\work\_tools\tmp
set TEMP=D:\work\_tools\tmp

del /f /q "D:\work\Loom\build\.ninja_log.restat" 2>nul
del /f /q "D:\work\Loom\build\JUCE\tools\.ninja_log.restat" 2>nul

"D:\work\_tools\ninja_new\bin\ninja.exe" -C D:\work\Loom\build
if errorlevel 1 exit /b 1
echo BUILD_OK
