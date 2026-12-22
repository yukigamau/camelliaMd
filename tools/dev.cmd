@echo off
setlocal
set "VSCMD_SKIP_SENDTELEMETRY=1"
set "VS=%ProgramFiles%\Microsoft Visual Studio\18\Community"
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
%*
exit /b %errorlevel%
