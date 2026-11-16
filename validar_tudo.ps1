param(
    [string]$CompilerPath,
    [ValidateRange(0, 10)][int]$ComprimentoMaximo = 8,
    [ValidateRange(10, 300)][int]$TimeoutSegundos = 60,
    [switch]$SemGUI
)

$ErrorActionPreference = 'Stop'
$projectRoot = $PSScriptRoot
$utf8 = New-Object System.Text.UTF8Encoding($false)
$executionId = (Get-Date -Format 'yyyyMMdd_HHmmss') + '_' + [Guid]::NewGuid().ToString('N').Substring(0, 8)
$reportDir = Join-Path $projectRoot ('relatorios\validacao_' + $executionId)
$logDir = Join-Path $reportDir 'logs'
$outputDir = Join-Path $reportDir 'saidas com espacos'
$fixtureDir = Join-Path $reportDir 'entradas'
New-Item -ItemType Directory -Path $logDir, $outputDir, $fixtureDir -Force | Out-Null
$steps = New-Object 'System.Collections.Generic.List[object]'
$state = @{ Compiler = $null; Version = ''; Statistics = @{}; Documents = @{} }
$powerShellExe = (Get-Process -Id $PID).Path

function Exigir([bool]$Condicao, [string]$Mensagem) {
    if (-not $Condicao) { throw $Mensagem }
}

function Escrever-UTF8([string]$Caminho, [string]$Texto) {
    [System.IO.File]::WriteAllText($Caminho, $Texto, $utf8)
}

# Argumentos vao diretamente para o processo; nao sao comandos de shell.
function Citar-Argumento([string]$Valor) {
    $builder = New-Object System.Text.StringBuilder
    [void]$builder.Append('"')
    $barras = 0
    foreach ($caractere in $Valor.ToCharArray()) {
        if ($caractere -eq [char]92) { $barras++; continue }
        if ($caractere -eq [char]34) {
            [void]$builder.Append(('\' * ($barras * 2 + 1)))
            [void]$builder.Append('"')
        } else {
            if ($barras) { [void]$builder.Append(('\' * $barras)) }
            [void]$builder.Append($caractere)
        }
        $barras = 0
    }
    if ($barras) { [void]$builder.Append(('\' * ($barras * 2))) }
    [void]$builder.Append('"')
    return $builder.ToString()
}

function Executar-Processo([string]$Programa, [string[]]$Argumentos, [string]$Nome,
                          [string[]]$Entrada = @(), [string]$Diretorio = $projectRoot) {
    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.FileName = $Programa
    $start.Arguments = (($Argumentos | ForEach-Object { Citar-Argumento $_ }) -join ' ')
    $start.WorkingDirectory = $Diretorio
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = $utf8
    $start.StandardErrorEncoding = $utf8
    if ($state.Compiler) {
        $start.EnvironmentVariables['PATH'] = (Split-Path -Parent $state.Compiler) + ';' + $env:PATH
    }
    $process = New-Object System.Diagnostics.Process
    $process.StartInfo = $start
    try {
        [void]$process.Start()
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        $writer = New-Object System.IO.StreamWriter($process.StandardInput.BaseStream, $utf8)
        try {
            if ($Entrada.Count) { $writer.Write(($Entrada -join "`n") + "`n") }
        } finally { $writer.Close() }
        if (-not $process.WaitForExit($TimeoutSegundos * 1000)) {
            # Somente o processo criado aqui e seus descendentes sao encerrados.
            & "$env:SystemRoot\System32\taskkill.exe" /PID $process.Id /T /F 2>&1 | Out-Null
            throw "Tempo limite de $TimeoutSegundos segundos em $Nome."
        }
        $process.WaitForExit()
        $result = [pscustomobject]@{
            Codigo = $process.ExitCode
            Saida = [string]$stdoutTask.Result
            Erro = [string]$stderrTask.Result
        }
        Escrever-UTF8 (Join-Path $logDir ($Nome + '.stdout.txt')) $result.Saida
        Escrever-UTF8 (Join-Path $logDir ($Nome + '.stderr.txt')) $result.Erro
        Escrever-UTF8 (Join-Path $logDir ($Nome + '.comando.txt')) ($Programa + "`r`n" + $start.Arguments)
        if ($Entrada.Count) { Escrever-UTF8 (Join-Path $logDir ($Nome + '.entrada.txt')) ($Entrada -join "`r`n") }
        return $result
    } finally { $process.Dispose() }
}

function Executar-Etapa([string]$Nome, [scriptblock]$Acao, [bool]$ExecutarSe = $true) {
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $status = 'APROVADO'
    $detail = ''
    if (-not $ExecutarSe) {
        $status = 'NAO_EXECUTADO'
        $detail = 'Dependencia indisponivel ou etapa desativada.'
    } else {
        Write-Host ('Testando: ' + $Nome)
        try { & $Acao | Out-Null }
        catch { $status = 'FALHOU'; $detail = $_.Exception.Message }
    }
    $watch.Stop()
    $steps.Add([pscustomobject]@{ Etapa = $Nome; Resultado = $status; Detalhe = $detail;
                               Segundos = [Math]::Round($watch.Elapsed.TotalSeconds, 3) })
    Write-Host (('[{0}] {1} {2}' -f $status, $Nome, $detail).Trim())
    return $status -eq 'APROVADO'
}

function Compilar-Alvo([string]$Nome, [string[]]$Flags) {
    $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
                   (Join-Path $projectRoot 'compilar.ps1'), '-CompilerPath', $state.Compiler) + $Flags
    $result = Executar-Processo $powerShellExe $arguments $Nome
    Exigir ($result.Codigo -eq 0) ("Falha ao compilar/executar $Nome. Consulte logs/$Nome.stderr.txt e stdout.txt.")
    return $result
}

function Executar-Menu([string]$Nome, [string[]]$Linhas, [bool]$EsperarErro = $false,
                      [string]$Diretorio = $projectRoot) {
    $result = Executar-Processo (Join-Path $projectRoot 'bin\lfa.exe') @() $Nome $Linhas $Diretorio
    Exigir ($result.Codigo -eq 0) ("Menu encerrou com codigo $($result.Codigo): $Nome.")
    if ($EsperarErro) { Exigir ($result.Erro -match 'ERRO:') 'O erro esperado nao foi informado.' }
    else { Exigir ([string]::IsNullOrWhiteSpace($result.Erro)) ("Erro inesperado: " + $result.Erro) }
    return $result
}

function Ler-Contrato([string]$Caminho) {
    Exigir (Test-Path -LiteralPath $Caminho) ("Arquivo nao gerado: $Caminho")
    $document = [System.IO.File]::ReadAllText($Caminho, $utf8) | ConvertFrom-Json
    $rootNames = @($document.PSObject.Properties.Name)
    Exigir (($rootNames -join '|') -ceq 'automato1') 'Raiz JSON diferente de automato1.'
    $body = $document.automato1
    $expected = @('alfabeto', 'estados', 'estados-finais', 'estados-iniciais', 'transicoes')
    Exigir ((@($body.PSObject.Properties.Name) -join '|') -ceq ($expected -join '|')) 'Nomes ou ordem dos campos incorretos.'
    foreach ($field in $expected) {
        Exigir ($body.$field -is [System.Array]) ("Campo deve ser array: $field")
        if ($field -cne 'transicoes') {
            foreach ($item in $body.$field) {
                Exigir (($item -is [string]) -and $item.Length -gt 0) ("Valor invalido em $field")
            }
        }
    }
    Exigir ($body.estados.Count -gt 0 -and $body.'estados-iniciais'.Count -gt 0) 'Faltam estados ou iniciais.'
    foreach ($q in @($body.'estados-iniciais') + @($body.'estados-finais')) {
        Exigir ($body.estados -ccontains $q) ("Estado nao declarado: $q")
    }
    foreach ($t in $body.transicoes) {
        Exigir (($t -is [System.Array]) -and $t.Count -eq 3) 'Tripla deve ter origem, destino e simbolo.'
        foreach ($item in $t) { Exigir ($item -is [string]) 'Tripla deve conter strings.' }
        Exigir (($body.estados -ccontains $t[0]) -and ($body.estados -ccontains $t[1])) 'Origem/destino nao declarados.'
        Exigir (($body.alfabeto -ccontains $t[2]) -or (Simbolo-Lambda $t[2])) 'Simbolo fora do alfabeto.'
    }
    return $body
}

function Simbolo-Lambda([string]$Simbolo) {
    return ($Simbolo -ceq 'e') -or (@('eps', 'epsilon', 'lambda') -ccontains $Simbolo.ToLowerInvariant()) -or
           ($Simbolo -ceq ([string][char]0x03BB)) -or ($Simbolo -ceq ([string][char]0x03B5))
}

# Oraculo independente do conversor: busca em pares (estado, posicao).
function Testar-AceitacaoJSON($Automato, [string]$Palavra) {
    $queue = New-Object 'System.Collections.Generic.Queue[object]'
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::Ordinal)
    foreach ($q in $Automato.'estados-iniciais') {
        if ($seen.Add($q + '|0')) { $queue.Enqueue(@($q, 0)) }
    }
    while ($queue.Count) {
        $current = $queue.Dequeue()
        $q = [string]$current[0]; $position = [int]$current[1]
        if ($position -eq $Palavra.Length -and ($Automato.'estados-finais' -ccontains $q)) { return $true }
        foreach ($t in $Automato.transicoes) {
            if ($t[0] -cne $q) { continue }
            if (Simbolo-Lambda $t[2]) { $next = $position }
            elseif ($Palavra.Substring($position).StartsWith([string]$t[2], [StringComparison]::Ordinal)) {
                $next = $position + $t[2].Length
            } else { continue }
            $key = [string]$t[1] + '|' + $next
            if ($seen.Add($key)) { $queue.Enqueue(@([string]$t[1], $next)) }
        }
    }
    return $false
}

function Gerar-Palavras([int]$Maximo) {
    $all = New-Object 'System.Collections.Generic.List[string]'
    $all.Add(''); $level = @('')
    for ($n = 1; $n -le $Maximo; $n++) {
        $next = New-Object 'System.Collections.Generic.List[string]'
        foreach ($prefix in $level) {
            foreach ($symbol in @('a', 'b')) { $next.Add($prefix + $symbol); $all.Add($prefix + $symbol) }
        }
        $level = $next.ToArray()
    }
    return $all.ToArray()
}

function Conferir-AFD($Body) {
    Exigir ($Body.'estados-iniciais'.Count -eq 1) 'AFD deve ter um unico inicial.'
    foreach ($q in $Body.estados) {
        foreach ($symbol in $Body.alfabeto) {
            $found = @($Body.transicoes | Where-Object { $_[0] -ceq $q -and $_[2] -ceq $symbol })
            Exigir ($found.Count -eq 1) ("AFD incompleto ou nao deterministico: $q / $symbol")
        }
    }
    foreach ($t in $Body.transicoes) { Exigir (-not (Simbolo-Lambda $t[2])) 'AFD contem lambda.' }
}

$aPath = Join-Path $projectRoot 'testes\entradas\entrada_A.json'
$bPath = Join-Path $projectRoot 'testes\entradas\entrada_B.json'
$outputs = @{}
foreach ($key in @('1', '2', '3', '4A', '4B', '6', '7', '8', '9')) {
    $outputs[$key] = Join-Path $outputDir ('op' + $key + '.json')
}

try {
    $compilerOK = Executar-Etapa 'Localizar compilador C' {
        $candidate = $CompilerPath
        if (-not $candidate) {
            foreach ($name in @('gcc.exe', 'clang.exe')) {
                $found = Get-Command $name -ErrorAction SilentlyContinue
                if ($found) { $candidate = $found.Source; break }
            }
        }
        if (-not $candidate) {
            foreach ($path in @('C:\msys64\ucrt64\bin\gcc.exe', 'C:\msys64\mingw64\bin\gcc.exe',
                'C:\mingw64\bin\gcc.exe', 'C:\MinGW\bin\gcc.exe', 'C:\w64devkit\bin\gcc.exe')) {
                if (Test-Path -LiteralPath $path) { $candidate = $path; break }
            }
        }
        Exigir ($candidate -and (Test-Path -LiteralPath $candidate)) 'GCC nao encontrado. Informe -CompilerPath.'
        $state.Compiler = (Resolve-Path -LiteralPath $candidate).Path
        $version = Executar-Processo $state.Compiler @('--version') 'compilador'
        Exigir ($version.Codigo -eq 0) 'Compilador nao iniciou corretamente.'
        $state.Version = ($version.Saida -split "`n")[0].Trim()
    }
    $fixturesOK = Executar-Etapa 'Conferir dois arquivos originais' {
        $a = Ler-Contrato $aPath; $b = Ler-Contrato $bPath
        Exigir ($a.'estados-iniciais'.Count -eq 2) 'A deve ter dois iniciais.'
        Exigir ($b.estados.Count -eq 4) 'B deve ter quatro estados.'
        $state.Documents['A'] = $a; $state.Documents['B'] = $b
    }
    $suiteOK = Executar-Etapa 'Compilar e executar suite C das dez opcoes' {
        $native = Compilar-Alvo 'suite_c' @('-Testar')
        Exigir ($native.Saida -match 'SUCESSO:') 'Suite nao informou sucesso.'
        $base = [regex]::Match($native.Saida, 'SUCESSO: (\d+) casos, (\d+) palavras, (\d+) verificacoes, (\d+)')
        $extra = [regex]::Match($native.Saida, 'OK operacoes 1 a 9: (\d+) palavras e (\d+) verificacoes')
        Exigir ($base.Success -and $extra.Success) 'Resumo da suite C incompleto.'
        $state.Statistics['CasosC'] = [int]$base.Groups[1].Value
        $state.Statistics['PalavrasC'] = [int]$base.Groups[2].Value + [int]$extra.Groups[1].Value
        $state.Statistics['EntradasInvalidasC'] = [int]$base.Groups[4].Value
    } $compilerOK
    $consoleOK = Executar-Etapa 'Compilar menu C' { Compilar-Alvo 'compilar_menu' @() } $compilerOK
    $guiOK = Executar-Etapa 'Compilar interface grafica C' { Compilar-Alvo 'compilar_gui' @('-GUI') } ($compilerOK -and -not $SemGUI)
    $guiDriverOK = Executar-Etapa 'Compilar teste da janela C' { Compilar-Alvo 'compilar_test_gui' @('-TesteGUI') } ($guiOK -and -not $SemGUI)
    [void](Executar-Etapa 'Testar janela em segundo plano' {
        $native = Executar-Processo (Join-Path $projectRoot 'bin\test_gui.exe') @(
            (Join-Path $projectRoot 'bin\lfa_gui.exe'), (Join-Path $projectRoot 'exemplos')) 'janela'
        Exigir ($native.Codigo -eq 0 -and $native.Saida -match 'SUCESSO GUI:') 'Teste da janela falhou. Consulte logs/janela.*.'
    } $guiDriverOK)

    $op1 = Executar-Etapa 'Opcao 1 - multiplos iniciais para AFN-lambda' {
        Executar-Menu 'op1' @('1', $aPath, $outputs['1'], '0')
        $body = Ler-Contrato $outputs['1']
        Exigir ($body.estados.Count -eq 4 -and $body.transicoes.Count -eq 8) 'Quantidade incorreta na opcao 1.'
        Exigir (($body.'estados-iniciais' -join '|') -ceq 'INICIAL0') 'Inicial incorreto na opcao 1.'
    } ($consoleOK -and $fixturesOK)
    $op2 = Executar-Etapa 'Opcao 2 - eliminar lambda' {
        Executar-Menu 'op2' @('2', $outputs['1'], $outputs['2'], '0')
        $body = Ler-Contrato $outputs['2']
        Exigir ($body.estados.Count -eq 4 -and $body.transicoes.Count -eq 10) 'Quantidade incorreta na opcao 2.'
        foreach ($t in $body.transicoes) { Exigir (-not (Simbolo-Lambda $t[2])) 'A opcao 2 deixou lambda.' }
    } $op1
    $op3 = Executar-Etapa 'Opcao 3 - AFN para AFD' {
        Executar-Menu 'op3' @('3', $aPath, $outputs['3'], '0')
        $body = Ler-Contrato $outputs['3']; Conferir-AFD $body
        Exigir ($body.estados.Count -eq 3 -and $body.transicoes.Count -eq 6) 'Quantidade incorreta na opcao 3.'
    } ($consoleOK -and $fixturesOK)
    $op4A = Executar-Etapa 'Opcao 4 - minimizar A' {
        Executar-Menu 'op4a' @('4', $outputs['3'], $outputs['4A'], '0')
        $body = Ler-Contrato $outputs['4A']; Conferir-AFD $body
        Exigir ($body.estados.Count -eq 2 -and ($body.'estados-finais' -join '|') -ceq 'M1') 'Minimo A incorreto.'
    } $op3
    $op4B = Executar-Etapa 'Opcao 4 - minimizar B' {
        Executar-Menu 'op4b' @('4', $bPath, $outputs['4B'], '0')
        $body = Ler-Contrato $outputs['4B']; Conferir-AFD $body
        Exigir ($body.estados.Count -eq 2 -and ($body.'estados-finais' -join '|') -ceq 'M0') 'Minimo B incorreto.'
    } ($consoleOK -and $fixturesOK)
    [void](Executar-Etapa 'Opcao 5 - consultar palavras, vazia e simbolo externo' {
        $words = @('', 'a', 'b', 'aa', 'ab', 'ba', 'bb', 'aba', 'abb', 'bba', 'bab', 'bbb', 'c')
        foreach ($kind in @('A', 'B')) {
            $path = if ($kind -ceq 'A') { $aPath } else { $bPath }
            $native = Executar-Menu ('op5_' + $kind) (@('5', $path) + $words + @(':voltar', '0'))
            $answers = [regex]::Matches($native.Saida, 'Palavra: (ACEITA|REJEITADA)')
            Exigir ($answers.Count -eq $words.Count) 'Quantidade incorreta de respostas de palavras.'
            for ($i = 0; $i -lt $words.Count; $i++) {
                $accept = $false
                if ($words[$i] -cne 'c') {
                    $accept = if ($kind -ceq 'A') { $words[$i].EndsWith('a') } else { ([regex]::Matches($words[$i], 'b').Count % 2) -eq 0 }
                }
                $expected = if ($accept) { 'ACEITA' } else { 'REJEITADA' }
                Exigir ($answers[$i].Groups[1].Value -ceq $expected) ("Resposta incorreta para '$($words[$i])' em $kind.")
            }
        }
    } ($consoleOK -and $fixturesOK))
    $productOK = $true
    foreach ($option in @(6, 7, 8)) {
        $oneOK = Executar-Etapa ("Opcao $option - operacao entre dois AFDs") {
            $key = [string]$option
            Executar-Menu ('op' + $key) @($key, $outputs['4A'], $outputs['4B'], $outputs[$key], '0')
            $body = Ler-Contrato $outputs[$key]; Conferir-AFD $body
            Exigir ($body.estados.Count -eq 4 -and $body.transicoes.Count -eq 8) 'Quantidade incorreta no produto.'
        } ($op4A -and $op4B)
        $productOK = $productOK -and $oneOK
    }
    $op9 = Executar-Etapa 'Opcao 9 - complemento' {
        Executar-Menu 'op9' @('9', $outputs['4A'], $outputs['9'], '0')
        $body = Ler-Contrato $outputs['9']; Conferir-AFD $body
        Exigir ($body.estados.Count -eq 2 -and ($body.'estados-finais' -join '|') -ceq 'M0') 'Complemento incorreto.'
    } $op4A
    [void](Executar-Etapa 'Opcao 10 - informar ausencia de resultado' {
        $native = Executar-Menu 'op10_vazio' @('10', '0')
        Exigir ($native.Saida -match 'Nenhum automato gerado') 'Ausencia de resultado nao informada.'
        Exigir ($native.Saida -notmatch 'Salvar JSON em') 'Pediu destino sem ter resultado.'
    } $consoleOK)
    [void](Executar-Etapa 'Opcao 10 - exportar todos os tipos de resultado' {
        $cases = @(
            @{ Key = '1'; Lines = @('1', $aPath) },
            @{ Key = '2'; Lines = @('2', $outputs['1']) },
            @{ Key = '3'; Lines = @('3', $aPath) },
            @{ Key = '4A'; Lines = @('4', $outputs['3']) },
            @{ Key = '4B'; Lines = @('4', $bPath) },
            @{ Key = '6'; Lines = @('6', $outputs['4A'], $outputs['4B']) },
            @{ Key = '7'; Lines = @('7', $outputs['4A'], $outputs['4B']) },
            @{ Key = '8'; Lines = @('8', $outputs['4A'], $outputs['4B']) },
            @{ Key = '9'; Lines = @('9', $outputs['4A']) }
        )
        foreach ($case in $cases) {
            $path = Join-Path $outputDir ('exportado_' + $case.Key + '.json')
            Executar-Menu ('op10_' + $case.Key) ($case.Lines + @('', '10', $path, '0'))
            $null = Ler-Contrato $path
            Exigir ([System.IO.File]::ReadAllText($path, $utf8) -ceq
                [System.IO.File]::ReadAllText($outputs[$case.Key], $utf8)) 'Exportacao alterou resultado ou formato.'
        }
        $state.Statistics['ResultadosExportadosMenu'] = $cases.Count
    } ($op1 -and $op2 -and $op3 -and $op4A -and $op4B -and $productOK -and $op9))
    [void](Executar-Etapa 'Opcao 10 - preservar resultado e confirmar sobrescrita' {
        $path = Join-Path $outputDir 'exportacao_persistente.json'
        Escrever-UTF8 $path 'MARCADOR_NAO_ALTERAR'
        $native = Executar-Menu 'op10_preservar_recusar' @(
            '3', $aPath, '', '5', $aPath, 'a', ':voltar',
            '4', $aPath, '3', '', '10', $path, 'n', '0') $true
        Exigir ($native.Saida -match 'Palavra: ACEITA') 'Consulta nao foi executada.'
        Exigir ([System.IO.File]::ReadAllText($path, $utf8) -ceq 'MARCADOR_NAO_ALTERAR') 'Sobrescreveu sem confirmacao.'
        Executar-Menu 'op10_preservar_confirmar' @(
            '1', $aPath, '', '3', $aPath, '', '5', $aPath, 'b', ':voltar',
            '4', $aPath, '3', '', '10', '', '10', $path, 's', '0') $true
        $null = Ler-Contrato $path
        Exigir ([System.IO.File]::ReadAllText($path, $utf8) -ceq
            [System.IO.File]::ReadAllText($outputs['3'], $utf8)) 'Ultimo resultado foi perdido ou nao foi atualizado.'
    } $op3)
    [void](Executar-Etapa 'Comparar linguagens dos nove resultados com oraculo independente' {
        $words = @(Gerar-Palavras $ComprimentoMaximo)
        $checked = 0
        foreach ($key in $outputs.Keys) { $state.Documents[$key] = Ler-Contrato $outputs[$key] }
        foreach ($word in $words) {
            $a = $word.EndsWith('a'); $b = ([regex]::Matches($word, 'b').Count % 2) -eq 0
            foreach ($key in $outputs.Keys) {
                $expected = switch ($key) {
                    '4B' { $b }
                    '6' { $a -or $b }
                    '7' { $a -and $b }
                    '8' { $a -and -not $b }
                    '9' { -not $a }
                    default { $a }
                }
                $actual = Testar-AceitacaoJSON $state.Documents[$key] $word
                Exigir ($actual -eq $expected) ("Linguagem incorreta em op$key para '$word'.")
                $checked++
            }
        }
        $state.Statistics['ComparacoesJSON'] = $checked
        $state.Statistics['ComprimentoMaximoJSON'] = $ComprimentoMaximo
    } ($op1 -and $op2 -and $op3 -and $op4A -and $op4B -and $productOK -and $op9))
    [void](Executar-Etapa 'Recusar e confirmar sobrescrita de arquivo' {
        $path = Join-Path $outputDir 'confirmacao.json'
        Escrever-UTF8 $path 'MARCADOR_NAO_ALTERAR'
        Executar-Menu 'sobrescrita_recusada' @('3', $aPath, $path, 'n', '0')
        Exigir ([System.IO.File]::ReadAllText($path, $utf8) -ceq 'MARCADOR_NAO_ALTERAR') 'Arquivo foi sobrescrito sem confirmacao.'
        Executar-Menu 'sobrescrita_confirmada' @('3', $aPath, $path, 's', '0')
        $body = Ler-Contrato $path
        Exigir ($body.estados.Count -eq 3) 'Sobrescrita confirmada nao gerou o AFD.'
    } ($consoleOK -and $fixturesOK))
    [void](Executar-Etapa 'JSON invalido e recuperacao do menu apos erro' {
        $path = Join-Path $fixtureDir 'invalido.json'
        Escrever-UTF8 $path '{"automato1":{}}'
        $native = Executar-Menu 'recuperacao_erro' @('3', $path, '5', $aPath, 'a', ':voltar', '0') $true
        Exigir ($native.Saida -match 'Palavra: ACEITA') 'Menu nao continuou funcionando apos erro.'
    } ($consoleOK -and $fixturesOK))
    [void](Executar-Etapa 'Selecao numerica dos seis exemplos e dos dois operandos' {
        $folder = Join-Path $projectRoot 'exemplos'
        $names = [string[]]@(Get-ChildItem -LiteralPath $folder -File |
            Where-Object { $_.Extension -ieq '.json' } | ForEach-Object { $_.Name })
        [Array]::Sort($names, [StringComparer]::Ordinal)
        $cases = @{
            'afd_a.json' = @('a', ''); 'afd_b.json' = @('bb', 'b')
            'afd_incompleto.json' = @('aa', 'b'); 'afd_minimizar.json' = @('a', '')
            'afn_lambda.json' = @('', 'b'); 'afn_multiplos_iniciais.json' = @('b', '')
        }
        foreach ($name in $cases.Keys) {
            $index = [Array]::IndexOf($names, $name) + 1
            Exigir ($index -gt 0) ('Exemplo ausente: ' + $name)
            $native = Executar-Menu ('seletor_' + $name) @('5', [string]$index,
                $cases[$name][0], $cases[$name][1], ':voltar', '0')
            Exigir ($native.Saida.Contains('Selecionado: exemplos/' + $name)) 'Numero escolheu arquivo incorreto.'
            $answers = [regex]::Matches($native.Saida, 'Palavra: (ACEITA|REJEITADA)')
            Exigir ($answers.Count -eq 2 -and $answers[0].Groups[1].Value -ceq 'ACEITA' -and
                $answers[1].Groups[1].Value -ceq 'REJEITADA') ('Respostas incorretas: ' + $name)
        }
        $aIndex = [string]([Array]::IndexOf($names, 'afd_a.json') + 1)
        $bIndex = [string]([Array]::IndexOf($names, 'afd_b.json') + 1)
        foreach ($option in @(6, 7, 8)) {
            $path = Join-Path $outputDir ('seletor_op' + $option + '.json')
            Executar-Menu ('seletor_binaria_' + $option) @([string]$option, $aIndex, $bIndex, $path, '0')
            $body = Ler-Contrato $path; Conferir-AFD $body
            foreach ($word in @('', 'a', 'b', 'ba', 'bba', 'abb')) {
                $a = $word.EndsWith('a'); $b = ([regex]::Matches($word, 'b').Count % 2) -eq 0
                $expected = if ($option -eq 6) { $a -or $b } elseif ($option -eq 7) { $a -and $b } else { $a -and -not $b }
                Exigir ((Testar-AceitacaoJSON $body $word) -eq $expected) 'Operacao binaria por numero incorreta.'
            }
        }
    } $consoleOK)
    [void](Executar-Etapa 'Descoberta de arquivos novos, Unicode, filtros e pastas vazias' {
        $isolated = Join-Path $fixtureDir 'seletor'
        $folder = Join-Path $isolated 'exemplos'
        New-Item -ItemType Directory -Path $folder -Force | Out-Null
        Copy-Item -LiteralPath (Join-Path $projectRoot 'exemplos\afd_a.json') -Destination (Join-Path $folder 'a com espacos.json')
        Copy-Item -LiteralPath (Join-Path $projectRoot 'exemplos\afd_b.json') -Destination (Join-Path $folder 'b.JSON')
        $unicodeName = 'teste ' + [char]0x00E1 + '.json'
        Copy-Item -LiteralPath (Join-Path $projectRoot 'exemplos\afd_a.json') -Destination (Join-Path $folder $unicodeName)
        Escrever-UTF8 (Join-Path $folder 'ignorar.txt') 'Nao e JSON'
        New-Item -ItemType Directory -Path (Join-Path $folder 'pasta.json') -Force | Out-Null
        $native = Executar-Menu 'seletor_filtros' @('5', '1', 'a', ':voltar',
            '5', '2', '', ':voltar', '5', '3', 'a', ':voltar', '0') $false $isolated
        Exigir ($native.Saida -notmatch 'ignorar.txt|pasta.json') 'Listou subpasta ou arquivo de outra extensao.'
        Exigir ($native.Saida.Contains('Selecionado: exemplos/' + $unicodeName)) 'Nao carregou caminho Unicode.'
        Exigir ([regex]::Matches($native.Saida, 'Palavra: ACEITA').Count -eq 3) 'Falha nos exemplos isolados.'
        Copy-Item -LiteralPath (Join-Path $projectRoot 'exemplos\afd_b.json') -Destination (Join-Path $folder '0 novo.json')
        $native = Executar-Menu 'seletor_novo' @('5', '1', '', ':voltar', '0') $false $isolated
        Exigir ($native.Saida.Contains('1 - 0 novo.json') -and $native.Saida -match 'Palavra: ACEITA') 'Arquivo novo nao apareceu automaticamente.'
        $empty = Join-Path $fixtureDir 'seletor_vazio'
        New-Item -ItemType Directory -Path (Join-Path $empty 'exemplos') -Force | Out-Null
        $native = Executar-Menu 'seletor_vazio' @('5', '1', '0', '5', $aPath, 'a', ':voltar', '0') $false $empty
        Exigir ($native.Saida -match 'Nenhum arquivo JSON listado' -and $native.Saida -match 'Palavra: ACEITA') 'Falha na pasta vazia ou caminho externo.'
        $missing = Join-Path $fixtureDir 'seletor_sem_pasta'
        New-Item -ItemType Directory -Path $missing -Force | Out-Null
        $native = Executar-Menu 'seletor_sem_pasta' @('5', $aPath, 'a', ':voltar', '0') $false $missing
        Exigir ($native.Saida -match 'Aviso:' -and $native.Saida -match 'Palavra: ACEITA') 'Falha no caminho externo sem pasta exemplos.'
    } ($consoleOK -and $fixturesOK))
    [void](Executar-Etapa 'Numeros invalidos, cancelamento e EOF na selecao' {
        $native = Executar-Menu 'seletor_invalido' @('5', '999', '-1', '18446744073709551616000', ' 1 ',
            'a', ':voltar', '6', '1', '0', '5', '', '5', '0', '0')
        Exigir ([regex]::Matches($native.Saida, 'Numero de arquivo invalido').Count -eq 3) 'Numero invalido nao foi tratado.'
        Exigir ($native.Saida -match 'Palavra: ACEITA') 'Nao recuperou a selecao apos numero invalido.'
        Executar-Menu 'seletor_eof_a' @('5')
        Executar-Menu 'seletor_eof_b' @('6', '1')
    } $consoleOK)
    [void](Executar-Etapa 'Cancelamento e opcao invalida no menu' {
        $native = Executar-Menu 'cancelamento' @('99', '3', '', '0')
        Exigir ($native.Saida -match 'Opcao invalida') 'Opcao invalida nao foi informada.'
    } $consoleOK)
} catch {
    $steps.Add([pscustomobject]@{ Etapa = 'Erro interno do validador'; Resultado = 'FALHOU';
        Detalhe = $_.Exception.Message; Segundos = 0 })
} finally {
    $failed = @($steps | Where-Object { $_.Resultado -eq 'FALHOU' })
    $passed = @($steps | Where-Object { $_.Resultado -eq 'APROVADO' })
    $skipped = @($steps | Where-Object { $_.Resultado -eq 'NAO_EXECUTADO' })
    $status = if ($failed.Count) { 'REPROVADO' } else { 'APROVADO' }
    $manual = @('Dialogos Abrir A, Abrir B e Salvar da interface grafica.',
                'Inspecao visual dos diagramas e sobreposicao de rotulos.',
                'ASan/UBSan nao sao executados por este script; dependem dos runtimes do compilador.')
    $report = [ordered]@{
        Resultado = $status; Execucao = $executionId; Data = [DateTimeOffset]::Now.ToString('o')
        Projeto = $projectRoot; Compilador = $state.Compiler; Versao = $state.Version
        Resumo = @{ Aprovadas = $passed.Count; Falhas = $failed.Count; NaoExecutadas = $skipped.Count }
        Estatisticas = $state.Statistics; Etapas = @($steps.ToArray()); VerificacoesManuais = $manual
    }
    Escrever-UTF8 (Join-Path $reportDir 'resultado.json') ($report | ConvertTo-Json -Depth 12)
    $lines = New-Object 'System.Collections.Generic.List[string]'
    $lines.Add('# Relatorio da validacao LFA C')
    $lines.Add(''); $lines.Add('Resultado: **' + $status + '**')
    $lines.Add(''); $lines.Add('Compilador: ' + $state.Version)
    $lines.Add(''); $lines.Add("Etapas aprovadas: $($passed.Count). Falhas: $($failed.Count). Nao executadas: $($skipped.Count).")
    $lines.Add(''); $lines.Add('| Etapa | Resultado | Segundos | Detalhe |')
    $lines.Add('| --- | --- | --- | --- |')
    foreach ($step in $steps) {
        $detail = ([string]$step.Detalhe).Replace('|', '/').Replace("`r", ' ').Replace("`n", ' ')
        $lines.Add('| ' + $step.Etapa + ' | ' + $step.Resultado + ' | ' + $step.Segundos + ' | ' + $detail + ' |')
    }
    $lines.Add(''); $lines.Add('## Estatisticas')
    $lines.Add('')
    foreach ($key in $state.Statistics.Keys) { $lines.Add('- ' + $key + ': ' + $state.Statistics[$key]) }
    $lines.Add(''); $lines.Add('## Evidencias e limites'); $lines.Add('')
    $lines.Add('A pasta logs contem os comandos, entradas, stdout e stderr de cada processo.')
    $lines.Add('A pasta saidas com espacos contem os JSONs produzidos pelo menu real.')
    $lines.Add('Cada execucao tem uma pasta nova; arquivos do usuario nao sao sobrescritos.')
    $lines.Add('APROVADO se refere ao escopo automatizado, nao a uma prova formal para todas as entradas possiveis.')
    $lines.Add('')
    foreach ($item in $manual) { $lines.Add('- Manual/nao coberto: ' + $item) }
    Escrever-UTF8 (Join-Path $reportDir 'RELATORIO.md') ($lines -join "`r`n")
    Write-Host ''
    Write-Host ("VALIDACAO $status - $($passed.Count) etapas aprovadas; $($failed.Count) falhas.")
    Write-Host ('Relatorio: ' + (Join-Path $reportDir 'RELATORIO.md'))
    Write-Host ('Dados: ' + (Join-Path $reportDir 'resultado.json'))
}

if ($failed.Count) { exit 1 }
exit 0
