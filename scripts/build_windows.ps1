param(
    [string]$BuildType = "Release",
    [string]$BuildSuite = "ON",
    [string]$BuildStandalone = "ON"
)

$ErrorActionPreference = "Stop"

Write-Host "==> Configurando VoxaChain para Windows (VST3)..." -ForegroundColor Cyan
cmake -B build-win -G "Visual Studio 17 2022" -A x64 `
    -DCMAKE_BUILD_TYPE=$BuildType `
    -DVOXACHAIN_BUILD_SUITE=$BuildSuite `
    -DVOXACHAIN_BUILD_STANDALONE=$BuildStandalone `
    -DVOXACHAIN_BUILD_TESTS=ON

Write-Host "==> Compilando suite VoxaChain ($BuildType)..." -ForegroundColor Cyan
cmake --build build-win --config $BuildType --parallel

Write-Host "==> Ejecutando pruebas automatizadas de DSP..." -ForegroundColor Cyan
ctest --test-dir build-win -C $BuildType --output-on-failure

Write-Host "`n==> ¡Listo! Plugins VST3 generados en: build-win\*_artefacts\$BuildType\VST3\" -ForegroundColor Green
Write-Host "Para instalarlos en Windows, copia las carpetas .vst3 a:" -ForegroundColor Yellow
Write-Host "  C:\Program Files\Common Files\VST3\" -ForegroundColor Yellow
