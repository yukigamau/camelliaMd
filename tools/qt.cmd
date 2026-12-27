@echo off
setlocal
if defined CAM_ARCH if /i not "%CAM_ARCH%"=="x64" if not defined QT_ROOT (echo Specify a Windows Qt kit using QT_ROOT.& exit /b 2)
if not defined QT_ROOT set "QT_ROOT=C:\Qt\6.12.1\msvc2022_64"
set "CMAKE_PREFIX_PATH=%QT_ROOT%"
if not exist "%QT_ROOT%\lib\Qt6Core.lib" goto mingw
set "PATH=%QT_ROOT%\bin;%PATH%"
call "%~dp0dev.cmd" %*
exit /b %errorlevel%
:mingw
if not defined GNU_ROOT set "GNU_ROOT=C:\Qt\Tools\mingw1510_64"
set "PATH=%QT_ROOT%\bin;%GNU_ROOT%\bin;C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\Ninja;%PATH%"
set "CMAKE_PREFIX_PATH=%QT_ROOT%"
%*
exit /b %errorlevel%
