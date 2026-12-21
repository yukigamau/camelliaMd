@echo off
setlocal
call "%~dp0dev.cmd" cmake -S . -B out/core-x64 -G Ninja -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DCMAKE_BUILD_TYPE=Release -DCAMELLIA_CORE_ONLY=ON
if errorlevel 1 exit /b 1
call "%~dp0dev.cmd" cmake --build out/core-x64
if errorlevel 1 exit /b 1
call "%~dp0dev.cmd" ctest --test-dir out/core-x64 --output-on-failure

