@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64
if %ERRORLEVEL% NEQ 0 echo VCVARS FAILED & exit /b 1
cd /d C:\Users\HuaWenbo\Documents\GitHub\ViGEmBus
"C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" sys\ViGEmBus.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /nologo /p:WindowsSDKInstalled=true /p:WindowsSDK_Desktop_Support=true /p:WindowsSDK_UAP_Support=true /p:EnableApiValidator=false /p:RunApiValidator=false /p:MatchingSdkPresent=true /p:MatchingWdkPresent=true
