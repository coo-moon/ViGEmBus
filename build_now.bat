@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
if %ERRORLEVEL% NEQ 0 (echo vcvars failed & exit /b 1)
cd /d C:\Users\HuaWenbo\Documents\GitHub\ViGEmBus

echo Building ViGEmBus.sys (Release x64)...
msbuild sys\ViGEmBus.vcxproj /p:Configuration=Release /p:Platform=x64 /p:SolutionDir=C:\Users\HuaWenbo\Documents\GitHub\ViGEmBus\ /p:MatchingWdkPresent=true /p:MatchingSdkPresent=true /p:DriverTargetPlatform=Universal /p:TargetPlatformVersion=10.0.22621.0 /p:WindowsSDKInstalled=true /p:WindowsSDK_Desktop_Support=true /p:WppConfigurationDirectories="C:\PROGRA~2\WI3CF2~1\10\bin\100226~1.0\x86\WPPCON~1\Rev1" /p:EnableApiValidator=false /p:RunApiValidator=false /t:Build /v:minimal /nologo

if %ERRORLEVEL% NEQ 0 (echo ViGEmBus FAILED & exit /b 1)
echo.
echo === ViGEmBus Build SUCCESS ===
exit /b 0
