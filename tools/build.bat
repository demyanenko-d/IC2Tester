@echo off
cd /d "%~dp0\.."
echo Building...
"%USERPROFILE%\.pico-sdk\ninja\v1.12.1\ninja.exe" -C build
if %ERRORLEVEL% EQU 0 (
    echo Done!
    timeout /t 1
) else (
    echo Build failed!
    pause
)
