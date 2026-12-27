@echo off
setlocal
set "VSCMD_SKIP_SENDTELEMETRY=1"
set "VS=%ProgramFiles%\Microsoft Visual Studio\18\Community"
if not defined CAM_ARCH set "CAM_ARCH=x64"
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=%CAM_ARCH% -host_arch=x64 >nul
if errorlevel 1 exit /b 1
%*
exit /b %errorlevel%
