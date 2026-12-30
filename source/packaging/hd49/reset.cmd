@echo off
echo Close the game first. This resets display, volume, speed and other HD preferences.
echo Campaigns, save states and the ogre.ini font setting are kept.
choice /c YN /m "Reset HD settings and play"
if errorlevel 2 exit /b 0
if not errorlevel 1 exit /b 1
call "%~dp0Start HD49.cmd" --reset-settings
