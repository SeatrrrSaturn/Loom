@echo off
setlocal
if not exist "D:\work\Loom\dist" mkdir "D:\work\Loom\dist"
"D:\work\_tools\nsis\nsis-3.11\makensis.exe" /V2 "D:\work\Loom\installer\installer.nsi"
if errorlevel 1 exit /b 1
echo SETUP_OK
