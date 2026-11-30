set cwd=%CD%

rem Ask vswhere for the MSBuild of Visual Studio 2026 (any edition, including Build Tools) rather than
rem naming install paths. The projects need its v145 toolset: the dependency bundle is built with it.
set MSBUILD_DIR=
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist %VSWHERE% goto NoVs2026
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -version [18.0^,19.0^) -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\amd64\MSBuild.exe`) do if not defined MSBUILD_DIR set MSBUILD_DIR=%%~dpi
if not defined MSBUILD_DIR goto NoVs2026
set PATH=%MSBUILD_DIR%;%PATH%
echo Using MSBuild from %MSBUILD_DIR%
goto Start

:NoVs2026
echo Visual Studio 2026 (or its Build Tools) is needed: the xLights dependency bundle is built with its v145 toolset.
goto error

:Start

rem work from the repository root wherever the script is run from
cd /d "%~dp0..\.."

rem Stage the prebuilt dependency bundle (wxWidgets, FFmpeg, curl, SDL2, ...) pinned by
rem xlights\ci_scripts\deps_version.txt, plus the VC++ redistributable for the installer.
powershell -NoProfile -ExecutionPolicy Bypass -File xlights\ci_scripts\fetch_dependencies.ps1 -Only Dependencies
if %ERRORLEVEL% NEQ 0 goto error
powershell -NoProfile -ExecutionPolicy Bypass -File xlights\ci_scripts\fetch_dependencies.ps1 -Only VCRedist
if %ERRORLEVEL% NEQ 0 goto error

cd xSchedule
msbuild.exe -m:10 xSchedule.sln -p:Configuration="Release" -p:Platform="x64"
if %ERRORLEVEL% NEQ 0 goto error

cd xSMSDaemon
msbuild.exe -m:10 xSMSDaemon.sln -p:Configuration="Release" -p:Platform="x64"
if %ERRORLEVEL% NEQ 0 goto error
cd ..

cd RemoteFalcon
msbuild.exe -m:10 RemoteFalcon.sln -p:Configuration="Release" -p:Platform="x64"
if %ERRORLEVEL% NEQ 0 goto error

cd /d "%cwd%"
goto exit

:error

@echo Error compiling xSchedule x64
cd /d "%cwd%"
pause
exit /b 1

:exit
