@echo off
setlocal
call "D:\work\_tools\msvc\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=D:\work\_tools\pylibs\cmake\data\bin;D:\work\_tools\ninja_new\bin;%PATH%
set NINJA_EXE=D:/work/_tools/ninja_new/bin/ninja.exe
set TMP=D:\work\_tools\tmp
set TEMP=D:\work\_tools\tmp
if not exist "%TMP%" mkdir "%TMP%"

if exist "D:\work\Loom\build\.ninja_log.restat" del /f /q "D:\work\Loom\build\.ninja_log.restat"
if exist "D:\work\Loom\build\.ninja_log" del /f /q "D:\work\Loom\build\.ninja_log"
if exist "D:\work\Loom\build\JUCE\tools\.ninja_log.restat" del /f /q "D:\work\Loom\build\JUCE\tools\.ninja_log.restat"
if exist "D:\work\Loom\build\JUCE\tools\.ninja_log" del /f /q "D:\work\Loom\build\JUCE\tools\.ninja_log"

cmake -S D:\work\Loom -B D:\work\Loom\build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_MAKE_PROGRAM=%NINJA_EXE% -DJUCE_LOCAL=D:/work/_deps/juce
if errorlevel 1 exit /b 1

cmake --build D:\work\Loom\build --parallel
if errorlevel 1 exit /b 1

echo BUILD_OK
