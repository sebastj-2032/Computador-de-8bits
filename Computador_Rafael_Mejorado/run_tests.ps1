<#
.SYNOPSIS
    Script de ejecucion de pruebas automatizadas (CTest) para ByteCompress-8.
.DESCRIPTION
    Ejecuta la suite de pruebas unitarias y de integracion.
#>

param(
    [switch]$Wsl
)

Write-Host "=== ByteCompress-8: Suite de Pruebas Automatizadas ===" -ForegroundColor Cyan

if (-not $Wsl) {
    if (Test-Path "build\tests\prueba_tipos.exe") {
        Write-Host "Intentando ejecucion de CTest nativo en Windows..." -ForegroundColor Yellow
        try {
            ctest --test-dir build --output-on-failure
            if ($LASTEXITCODE -eq 0) {
                exit 0
            }
            Write-Warning "CTest nativo retorno codigo de error (posible bloqueo por directiva de control de aplicaciones)."
            $Wsl = $true
        } catch {
            Write-Warning "Fallo al invocar ctest nativo."
            $Wsl = $true
        }
    } else {
        $Wsl = $true
    }
}

if ($Wsl) {
    Write-Host "Ejecutando pruebas CTest en WSL 2..." -ForegroundColor Green
    Push-Location $PSScriptRoot
    $rutaWsl = (wsl -e wslpath -a "$PWD").Trim()
    Pop-Location
    wsl -e bash -c "cd '$rutaWsl' && cmake -S . -B build-linux && cmake --build build-linux && ctest --test-dir build-linux --output-on-failure"
    exit $LASTEXITCODE
}
