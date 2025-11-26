@echo off
cd /d "%~dp0\.."

echo [1/4] Building...
"%USERPROFILE%\.pico-sdk\ninja\v1.12.1\ninja.exe" -C build
if %ERRORLEVEL% NEQ 0 exit /b 1

echo [2/4] Resetting Pico to bootloader...
"%USERPROFILE%\.pico-sdk\picotool\2.2.0-a4\picotool\picotool.exe" reboot -f -u >nul 2>&1

echo [3/4] Waiting for bootloader...
timeout /t 3 /nobreak >nul

echo [4/4] Flashing...
for %%D in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do (
    if exist "%%D:\INFO_UF2.TXT" (
        copy /Y "build\SpeccyTester.uf2" "%%D:\" >nul
        echo Done! Flashed to %%D:
        timeout /t 2
        exit /b 0
    )
)
echo ERROR: Pico not found!
pause
exit /b 1
