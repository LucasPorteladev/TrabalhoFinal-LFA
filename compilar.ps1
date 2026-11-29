param(
    [string]$CompilerPath,
    [switch]$Executar,
    [switch]$Web
)

$ErrorActionPreference = 'Stop'
if (-not $CompilerPath) {
    foreach ($commandName in @('gcc.exe', 'clang.exe')) {
        $found = Get-Command $commandName -CommandType Application -ErrorAction SilentlyContinue
        if ($found) { $CompilerPath = $found.Source; break }
    }
}
if (-not $CompilerPath -and $env:SystemDrive) {
    # Procura as instalações usuais a partir da unidade do Windows.
    foreach ($relativePath in @(
        'msys64\ucrt64\bin\gcc.exe',
        'msys64\mingw64\bin\gcc.exe',
        'mingw64\bin\gcc.exe',
        'MinGW\bin\gcc.exe',
        'w64devkit\bin\gcc.exe'
    )) {
        $candidate = Join-Path "$env:SystemDrive\" $relativePath
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { $CompilerPath = $candidate; break }
    }
}
if (-not $CompilerPath -and $env:ProgramFiles) {
    $candidate = Join-Path $env:ProgramFiles 'LLVM\bin\clang.exe'
    if (Test-Path -LiteralPath $candidate -PathType Leaf) { $CompilerPath = $candidate }
}
if (-not $CompilerPath -or -not (Test-Path -LiteralPath $CompilerPath -PathType Leaf)) {
    throw 'Compilador C nao encontrado. Use GCC/MinGW-w64 ou informe -CompilerPath com o caminho de gcc.exe.'
}

# Resolve a opção do usuário antes de usar a raiz do clone como diretório de trabalho.
$CompilerPath = (Resolve-Path -LiteralPath $CompilerPath).ProviderPath
$previousPath = $env:PATH
Push-Location -LiteralPath $PSScriptRoot
try {
    New-Item -ItemType Directory -Path 'bin' -Force | Out-Null
    $sources = @(
        Get-ChildItem -LiteralPath 'src\comum' -Filter '*.c' -File
        Get-ChildItem -Path 'src\exercicio*\*.c' -File
    )
    $compilerArgs = @('-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-O2')
    $compilerArgs += @($sources | ForEach-Object { Resolve-Path -LiteralPath $_.FullName -Relative })
    if ($Web) {
        $compilerArgs += 'src\interface\lote.c'
        $exePath = '.\bin\lfa_lote.exe'
    } else {
        $compilerArgs += @('src\interface\menu.c', 'src\interface\arquivos_entrada.c')
        $exePath = '.\bin\lfa.exe'
    }
    $compilerArgs += @('-o', $exePath)

    # Inclui as DLLs do toolchain ao compilar e ao iniciar o executável.
    $env:PATH = (Split-Path -Parent $CompilerPath) + ';' + $env:PATH
    & $CompilerPath @compilerArgs
    if ($LASTEXITCODE -ne 0) { throw "Falha na compilacao C (codigo $LASTEXITCODE)." }
    Write-Host "Executavel: $exePath"
    if ($Executar) {
        if ($Web) { & python 'web\servidor.py' --motor $exePath }
        else { & $exePath }
        if ($LASTEXITCODE -ne 0) { throw "Execucao terminou com codigo $LASTEXITCODE." }
    }
} finally {
    $env:PATH = $previousPath
    Pop-Location
}
