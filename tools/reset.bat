@echo off
echo Resetting Pico to bootloader...
"%USERPROFILE%\.pico-sdk\picotool\2.2.0-a4\picotool\picotool.exe" reboot -f -u
timeout /t 2
