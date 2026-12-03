@echo off
setlocal EnableDelayedExpansion

set "PROJ=%~dp0"
if "%PROJ:~-1%"=="\" set "PROJ=%PROJ:~0,-1%"
set "IDF_PROFILE=C:\Espressif\tools\Microsoft.v5.5.6.PowerShell_profile.ps1"

if not exist "%IDF_PROFILE%" (
    echo [ERROR] ESP-IDF activation script not found:
    echo   %IDF_PROFILE%
    echo Edit IDF_PROFILE at the top of this script.
    pause
    exit /b 1
)

echo.
echo === Detecting ESP32 serial ports ===
set "PORTFILE=%TEMP%\esp_ports_%RANDOM%%RANDOM%.txt"
powershell -NoProfile -Command "Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match 'COM\d+' -and $_.DeviceID -match 'VID_303A|VID_10C4|VID_1A86|VID_0403' } | ForEach-Object { if ($_.Name -match '(COM\d+)') { $Matches[1] } }" > "%PORTFILE%" 2>nul

set /a COUNT=0
for /f "usebackq delims=" %%P in ("%PORTFILE%") do (
    set /a COUNT+=1
    set "PORT!COUNT!=%%P"
)
if exist "%PORTFILE%" del "%PORTFILE%" >nul 2>&1

if !COUNT! EQU 0 (
    echo [ERROR] No ESP32 serial port found.
    echo Check the USB cable and Device Manager for an Espressif / CP210x / CH340 port.
    pause
    exit /b 1
)

if !COUNT! EQU 1 (
    set "PORT=!PORT1!"
    echo Detected port: !PORT!
    goto :do_flash
)

echo Multiple serial ports detected:
for /l %%I in (1,1,!COUNT!) do echo   %%I^) !PORT%%I!
set "SEL="
set /p "SEL=Select 1-!COUNT! or type a COM port: "
if not defined SEL (
    echo [ERROR] Nothing entered.
    pause
    exit /b 1
)

set "PORT="
for /l %%I in (1,1,!COUNT!) do (
    if /i "%%I"=="!SEL!" set "PORT=!PORT%%I!"
)
if not defined PORT (
    echo !SEL!| findstr /i /r /b /e "COM[0-9][0-9]*" >nul
    if !errorlevel! EQU 0 set "PORT=!SEL!"
)
if not defined PORT (
    echo [ERROR] Invalid input: !SEL!
    pause
    exit /b 1
)

:do_flash
echo.
echo === Building and flashing to %PORT% ===
powershell -NoProfile -ExecutionPolicy Bypass -Command "& { . '%IDF_PROFILE%' | Out-Null; Set-Location '%PROJ%'; idf.py -p %PORT% flash; exit $LASTEXITCODE }"
if errorlevel 1 (
    echo.
    echo [ERROR] Build or flash failed. Check that the port is not in use.
    pause
    exit /b 1
)

echo.
echo === Flash done: %PORT% ===
echo Run test.cmd to view the serial output.
pause
