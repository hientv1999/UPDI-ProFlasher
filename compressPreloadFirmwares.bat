@echo off
REM Activate conda env in this same window
call "C:\Users\xander.to\AppData\Local\anaconda3\Scripts\activate.bat" base

REM Run your Python script
python python_scripts/compressPreloadFirmwares.py

REM Custom prompt and wait for Enter
echo.
echo Finish compressing firmwares. Hit Enter to exit
set /p=