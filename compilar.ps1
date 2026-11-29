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
if (-not $CompilerPath) {
    foreach ($candidate in @(
        'C:\msys64\ucrt64\bin\gcc.exe',
        'C:\msys64\mingw64\bin\gcc.exe',
        'C:\mingw64\bin\gcc.exe',
        'C:\MinGW\bin\gcc.exe',
        'C:\w64devkit\bin\gcc.exe',
        'C:\Program Files\LLVM\bin\clang.exe'
    )) {
        if (Test-Path -LiteralPath $candidate) { $CompilerPath = $candidate; break }
    }
}
if (-not $CompilerPath -or -not (Test-Path -LiteralPath $CompilerPath -PathType Leaf)) {
    throw 'Compilador C nao encontrado. Use GCC/MinGW-w64 ou informe -CompilerPath com o caminho de gcc.exe.'
}

$CompilerPath = (Resolve-Path -LiteralPath $CompilerPath).ProviderPath
$root = $PSScriptRoot
$binDir = Join-Path $root 'bin'
New-Item -ItemType Directory -Path $binDir -Force | Out-Null
$sources = @(
    Get-ChildItem -LiteralPath (Join-Path $root 'src\comum') -Filter '*.c' -File
    Get-ChildItem -Path (Join-Path $root 'src\exercicio*\*.c') -File
)
$compilerArgs = @('-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-O2')
$compilerArgs += $sources.FullName
if ($Web) {
    $compilerArgs += Join-Path $root 'src\interface\lote.c'
    $name = 'lfa_lote.exe'
} else {
    $compilerArgs += Join-Path $root 'src\interface\menu.c'
    $compilerArgs += Join-Path $root 'src\interface\arquivos_entrada.c'
    $name = 'lfa.exe'
}
$exePath = Join-Path $binDir $name
$compilerArgs += @('-o', $exePath)

# Ajuda o compilador e o executavel a encontrarem as DLLs do proprio MinGW.
$previousPath = $env:PATH
$env:PATH = (Split-Path -Parent $CompilerPath) + ';' + $env:PATH
try {
    & $CompilerPath @compilerArgs
    if ($LASTEXITCODE -ne 0) { throw "Falha na compilacao C (codigo $LASTEXITCODE)." }
    Write-Host "Executavel: $exePath"
    if ($Executar) {
        Push-Location -LiteralPath $root
        try {
            if ($Web) { & python (Join-Path $root 'web\servidor.py') --motor $exePath }
            else { & $exePath }
            if ($LASTEXITCODE -ne 0) { throw "Execucao terminou com codigo $LASTEXITCODE." }
        } finally { Pop-Location }
    }
} finally { $env:PATH = $previousPath }
