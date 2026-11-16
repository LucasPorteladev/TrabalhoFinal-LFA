param(
    [string]$CompilerPath,
    [switch]$Executar,
    [switch]$Testar,
    [switch]$GUI,
    [switch]$TesteGUI,
    [switch]$Sanitizar
)

$ErrorActionPreference = 'Stop'
if (([int]$GUI.IsPresent + [int]$Testar.IsPresent + [int]$TesteGUI.IsPresent) -gt 1) {
    throw 'Escolha somente um alvo: -GUI, -Testar ou -TesteGUI.'
}
if (-not $CompilerPath) {
    foreach ($commandName in @('gcc.exe', 'clang.exe')) {
        $found = Get-Command $commandName -ErrorAction SilentlyContinue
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
if (-not $CompilerPath -or -not (Test-Path -LiteralPath $CompilerPath)) {
    throw 'Compilador C nao encontrado. Use GCC/MinGW-w64 ou informe -CompilerPath com o caminho de gcc.exe.'
}

$root = $PSScriptRoot
$binDir = Join-Path $root 'bin'
New-Item -ItemType Directory -Path $binDir -Force | Out-Null
$sources = @(
    'src\comum\util.c', 'src\comum\automato.c', 'src\comum\operacoes_auxiliares.c',
    'src\comum\executar_operacao.c', 'src\comum\arquivos_json.c',
    'src\exercicio1\multiplos_iniciais.c', 'src\exercicio2\eliminar_lambda.c',
    'src\exercicio3\converter_afn_afd.c', 'src\exercicio4\minimizar_afd.c',
    'src\exercicio5\testar_palavras.c', 'src\exercicio6\uniao.c',
    'src\exercicio7\interseccao.c', 'src\exercicio8\subtracao.c', 'src\exercicio9\complemento.c',
    'src\exercicio10\gerar_json.c'
)
$compilerArgs = @('-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-O2')
if ($Testar) {
    $sources += @('testes\test_conversao.c', 'testes\test_operacoes.c', 'testes\test_exportacao.c')
    $name = 'test_conversao.exe'
    $compilerArgs = @('-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-O0', '-g')
} elseif ($TesteGUI) {
    $sources += 'testes\test_gui_windows.c'
    $name = 'test_gui.exe'
    $compilerArgs += '-municode'
} elseif ($GUI) {
    $sources += 'src\interface\grafica_windows.c'
    $name = 'lfa_gui.exe'
    $compilerArgs += '-mwindows'
} else {
    $sources += @('src\interface\menu.c', 'src\interface\arquivos_exemplos.c', 'src\main.c')
    $name = 'lfa.exe'
}
if ($Sanitizar) { $compilerArgs += @('-fsanitize=address,undefined', '-fno-omit-frame-pointer') }
$compilerArgs += $sources | ForEach-Object { Join-Path $root $_ }
$exePath = Join-Path $binDir $name
$compilerArgs += @('-o', $exePath)
if ($GUI) { $compilerArgs += @('-lcomdlg32', '-lgdi32', '-luser32', '-lm') }
if ($TesteGUI) { $compilerArgs += '-luser32' }

# Ajuda o compilador e o executavel a encontrarem as DLLs do proprio MinGW.
$previousPath = $env:PATH
$env:PATH = (Split-Path -Parent $CompilerPath) + ';' + $env:PATH
try {
    & $CompilerPath @compilerArgs
    if ($LASTEXITCODE -ne 0) { throw "Falha na compilacao C (codigo $LASTEXITCODE)." }
    Write-Host "Executavel: $exePath"
    if ($Testar -or $Executar) {
        Push-Location -LiteralPath $root
        try {
            if ($Testar) { & $exePath (Join-Path $root 'testes') }
            elseif ($TesteGUI) { & $exePath (Join-Path $binDir 'lfa_gui.exe') (Join-Path $root 'exemplos') }
            else { & $exePath }
            if ($LASTEXITCODE -ne 0) { throw "Execucao terminou com codigo $LASTEXITCODE." }
        } finally { Pop-Location }
    }
} finally { $env:PATH = $previousPath }
