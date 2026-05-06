@echo off
setlocal enabledelayedexpansion
echo ================================================
echo  Building DMF ^& ViGEmBus (Release x64^)
echo ================================================
echo.

set "VS=C:\Program Files\Microsoft Visual Studio\2022\Community"
set "GIT=C:\Users\HuaWenbo\Documents\GitHub"

call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo ERROR: vcvarsall.bat failed
    exit /b 1
)

echo === Step 1: Apply DMF patches ===
rem The DMF projects use $(LatestTargetPlatformVersion) which is broken with WDK 26100.
rem Fix: replace $(LatestTargetPlatformVersion) with 10.0.26100.0 in all DMF vcxproj files.

set "DMF_SOLUTION=%GIT%\DMF\Dmf\Solution"

for %%F in (
    "DmfK\DmfK.vcxproj"
    "DmfKFramework\DmfKFramework.vcxproj"
    "DmfKModules.Library\DmfKModules.Library.vcxproj"
    "DmfKModules.Template\DmfKModules.Template.vcxproj"
) do (
    echo   Patching %%F...
    powershell -Command "(Get-Content '%DMF_SOLUTION%\%%F') -replace '\$\(LatestTargetPlatformVersion\)', '10.0.22621.0' | Set-Content '%DMF_SOLUTION%\%%F'"
)

echo   Done.
echo.

echo === Step 2: Build DMF DmfK.lib ===
cd /d "%GIT%\DMF"
msbuild Dmf\Solution\DmfK\DmfK.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /nologo
if %ERRORLEVEL% NEQ 0 (
    echo ERROR: DmfK build failed
    exit /b 1
)

echo === Step 3: Build DMF Module Template libs ===
msbuild Dmf\Solution\DmfKFramework\DmfKFramework.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /nologo
if %ERRORLEVEL% NEQ 0 (
    echo WARNING: DmfKFramework build failed (may be ok if not needed^)
)

msbuild Dmf\Solution\DmfKModules.Template\DmfKModules.Template.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /nologo
if %ERRORLEVEL% NEQ 0 (
    echo WARNING: DmfKModules.Template build failed (may be ok if not needed^)
)

msbuild Dmf\Solution\DmfKModules.Library\DmfKModules.Library.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /nologo
if %ERRORLEVEL% NEQ 0 (
    echo WARNING: DmfKModules.Library build failed (may be ok if not needed^)
)

echo.
echo === Step 4: Build ViGEmBus.sys ===
cd /d "%GIT%\ViGEmBus"
msbuild sys\ViGEmBus.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /nologo
if %ERRORLEVEL% NEQ 0 (
    echo ERROR: ViGEmBus build failed
    exit /b 1
)

echo.
echo ================================================
echo === BUILD SUCCESS ===
echo ================================================
echo.
echo Looking for output files...

dir /s /b "%GIT%\ViGEmBus\*ViGEmBus.sys" 2>nul
dir /s /b "%GIT%\ViGEmBus\*ViGEmBus.pdb" 2>nul
dir /s /b "%GIT%\ViGEmBus\*ViGEmBus.inf" 2>nul

echo.
echo DMF libraries:
dir /s /b "%GIT%\*.lib" 2>nul | findstr /i "DmfK"

exit /b 0
