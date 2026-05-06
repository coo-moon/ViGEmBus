$ErrorActionPreference = "Stop"
Write-Host "=== Building DMF + ViGEmBus (Release x64) ===" -ForegroundColor Cyan

$vsPath = "C:\Program Files\Microsoft Visual Studio\2022\Community"
$vcvars = "$vsPath\VC\Auxiliary\Build\vcvarsall.bat"
$dmfDir = "C:\Users\HuaWenbo\Documents\GitHub\DMF"
$vigemDir = "C:\Users\HuaWenbo\Documents\GitHub\ViGEmBus"
$gitDir = "C:\Users\HuaWenbo\Documents\GitHub"

# Build DMF
Write-Host "`n[1/2] Building DMF DmfK.lib (Release x64)..." -ForegroundColor Yellow
$buildDmf = @"
call `"$vcvars`" x64 >nul 2>&1
cd /d `"$dmfDir`"
msbuild Dmf\Solution\DmfK\DmfK.vcxproj /p:Configuration=Release /p:Platform=x64 /p:WindowsTargetPlatformVersion=10.0.26100.0 /t:Build /v:minimal /nologo
"@
$out = cmd.exe /c $buildDmf 2>&1
if ($LASTEXITCODE -ne 0) {
    Write-Host "DMF build FAILED!" -ForegroundColor Red
    Write-Host $out
    exit 1
}
# Show only errors/warnings
$out -split "`n" | Where-Object { $_ -match "(error |warning |FAILED|SUCCESS)" } | ForEach-Object { Write-Host $_ }
Write-Host "  DMF build OK" -ForegroundColor Green

# Verify DMF libs
$dmfLib = "$gitDir\Release\x64\lib\DmfK\DmfK.lib"
$dmfTemplLib = "$gitDir\Release\x64\individual_libs\DmfKModules.Template\DmfKModules.Template.lib"
if (-not (Test-Path $dmfLib)) {
    Write-Host "DMF lib not found: $dmfLib" -ForegroundColor Red
    Write-Host "Searching..."
    Get-ChildItem -Path $gitDir -Recurse -Filter "DmfK.lib" -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "  Found: $($_.FullName)" }
    exit 1
}
Write-Host "  DmfK.lib: $dmfLib"

# Build ViGEmBus
Write-Host "`n[2/2] Building ViGEmBus.sys (Release x64)..." -ForegroundColor Yellow
$buildVigem = @"
call `"$vcvars`" x64 >nul 2>&1
cd /d `"$vigemDir`"
msbuild sys\ViGEmBus.vcxproj /p:Configuration=Release /p:Platform=x64 /p:WindowsTargetPlatformVersion=10.0.26100.0 /t:Build /v:minimal /nologo
"@
$out2 = cmd.exe /c $buildVigem 2>&1
if ($LASTEXITCODE -ne 0) {
    Write-Host "ViGEmBus build FAILED!" -ForegroundColor Red
    Write-Host $out2
    exit 1
}
$out2 -split "`n" | Where-Object { $_ -match "(error |warning |FAILED|SUCCESS|\.sys)" } | ForEach-Object { Write-Host $_ }
Write-Host "  ViGEmBus build OK" -ForegroundColor Green

# Show result
Write-Host "`n=== Build Complete ===" -ForegroundColor Cyan
Write-Host "Looking for output..."
Get-ChildItem -Path $vigemDir -Recurse -Filter "ViGEmBus.sys" -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "Driver: $($_.FullName) ($('{0:N0}' -f $_.Length) bytes)" -ForegroundColor Green }
Get-ChildItem -Path $vigemDir -Recurse -Filter "ViGEmBus.inf" -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "INF:    $($_.FullName)" }
