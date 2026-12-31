@echo off
setlocal
rem Keep the alternate HDC port local to this launcher and its children.
set "OHOS_HDC_SERVER_PORT=18710"
set "IDE=%ProgramFiles%\Huawei\DevEco Studio"
set "HDC=%IDE%\sdk\default\openharmony\toolchains\hdc.exe"
set "PROJECT=%~dp0..\out\harmony-arm64\harmonyos-build"
if not exist "%PROJECT%\entry\src\main\module.json5" (
    echo Missing project. Run tools\harmony.ps1 project first.
    pause
    exit /b 1
)
if not exist "%HDC%" (
    echo HDC not found at "%HDC%"
    pause
    exit /b 1
)
echo HDC port %OHOS_HDC_SERVER_PORT%. Unlock your phone and allow USB debugging.
"%HDC%" list targets
powershell.exe -NoProfile -Command "Start-Sleep -Seconds 3"
"%HDC%" list targets -v
if /i "%~1"=="--check" exit /b
echo Close all DevEco Studio windows before continuing.
pause
start "" "%IDE%\bin\devecostudio64.exe" "%PROJECT%"
