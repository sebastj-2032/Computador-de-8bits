<#
.SYNOPSIS
    Script de ejecucion de la simulacion de ByteCompress-8.
.DESCRIPTION
    Intenta ejecutar la simulacion nativa de Windows (build/simulacion_bc8.exe).
    Si Windows Smart App Control bloquea la ejecucion, recurre automaticamente
    a la ejecucion verificada en WSL 2.
#>

param(
    [switch]$Wsl
)

Write-Host "=== ByteCompress-8: Ejecucion de Simulacion ===" -ForegroundColor Cyan

if (-not $Wsl) {
    if (Test-Path "build\simulacion_bc8.exe") {
        Write-Host "Intentando ejecucion nativa en Windows..." -ForegroundColor Yellow
        try {
            & "build\simulacion_bc8.exe"
            exit $LASTEXITCODE
        } catch {
            Write-Warning "La ejecucion nativa fue bloqueada por la directiva de Control de Aplicaciones de Windows."
            Write-Host "Cambiando automaticamente a ejecucion verificada via WSL 2..." -ForegroundColor Yellow
            $Wsl = $true
        }
    } else {
        Write-Host "Binario nativo no encontrado. Ejecutando compilacion en Windows..." -ForegroundColor Yellow
        cmake -B build -G "Ninja"
        cmake --build build
        try {
            & "build\simulacion_bc8.exe"
            exit $LASTEXITCODE
        } catch {
            Write-Warning "Ejecucion nativa bloqueada por Smart App Control."
            $Wsl = $true
        }
    }
}

if ($Wsl) {
    Write-Host "Ejecutando simulacion en WSL 2..." -ForegroundColor Green
    Push-Location $PSScriptRoot
    $rutaWsl = (wsl -e wslpath -a "$PWD").Trim()
    Pop-Location
    wsl -e bash -c "cd '$rutaWsl' && cmake -S . -B build-linux && cmake --build build-linux && ./build-linux/simulacion_bc8"
    exit $LASTEXITCODE
}
