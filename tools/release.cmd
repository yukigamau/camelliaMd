@echo off
setlocal
if "%~1"=="" exit /b 2
if not "%~1"=="%~nx1" exit /b 2
if "%~1"==".." exit /b 2
if exist "out\%~1" (echo Specify a fresh directory.& exit /b 2)
call "%~dp0qt.cmd" cmake -S . -B "out\%~1" -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
call "%~dp0qt.cmd" cmake --build "out\%~1" --parallel 8
if errorlevel 1 exit /b 1
call "%~dp0qt.cmd" ctest --test-dir "out\%~1" --output-on-failure
if errorlevel 1 exit /b 1
python tools/package.py "out\%~1"
if errorlevel 1 exit /b 1
python tools/verify.py "out\%~1"
exit /b %errorlevel%
