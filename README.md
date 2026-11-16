# Trabalho LFA — Operações com autômatos em C

Aplicação em C11 para converter autômatos finitos, minimizar AFDs, testar
palavras e realizar operações entre linguagens regulares. Possui um menu no
terminal e uma interface gráfica nativa para Windows. Os autômatos são
carregados e exportados em JSON.

## Funcionalidades

| Opção | Operação | Entrada e resultado |
| --- | --- | --- |
| 1 | Converter múltiplos iniciais para AFN-lambda | Cria um inicial único com transições lambda para os iniciais anteriores. |
| 2 | Eliminar transições lambda | Produz um AFN equivalente sem transições lambda. |
| 3 | Converter AFN para AFD | Usa construção de subconjuntos e produz um AFD completo. Aceita entrada com lambda. |
| 4 | Minimizar AFD | Completa o AFD, remove estados inacessíveis e reúne estados equivalentes. |
| 5 | Testar palavras | Verifica aceitação em AFN, AFN-lambda ou AFD, incluindo a palavra vazia. |
| 6 | União | Produz um AFD que aceita palavras aceitas por A ou por B. |
| 7 | Intersecção | Produz um AFD que aceita palavras aceitas pelos dois operandos. |
| 8 | Subtração A − B | Produz um AFD que aceita palavras de A que não pertencem a B. |
| 9 | Complemento | Produz um AFD que aceita as palavras rejeitadas pela entrada, sobre seu alfabeto. |
| 10 | Exportar JSON | Exibe e salva o último autômato gerado na sessão. |

As opções 4 e 6–9 exigem um AFD: um único inicial, ausência de lambda e no
máximo um destino por estado/símbolo. Transições ausentes são completadas
quando necessário. Para usar um AFN nessas operações, converta-o pela opção 3.

## Requisitos

- Compilador C com suporte a C11, como GCC.
- No Windows: GCC/MinGW-w64 e PowerShell para os scripts fornecidos.
- No Linux: GCC e Make para o terminal e a suíte de algoritmos.

O núcleo usa a biblioteca padrão de C e um leitor JSON próprio. A interface
gráfica utiliza Win32/GDI. A listagem de arquivos do terminal usa Win32 no
Windows e funções POSIX no Linux.

## Compilar e executar

### Windows

Abra o PowerShell na raiz do projeto, onde estão `src/` e `compilar.ps1`.

Para compilar e executar o menu:

```powershell
.\compilar.ps1 -Executar
```

Para compilar e abrir a interface gráfica:

```powershell
.\compilar.ps1 -GUI -Executar
```

O script procura o compilador no PATH e em diretórios comuns. Se necessário,
informe o caminho explicitamente:

```powershell
.\compilar.ps1 -CompilerPath "C:\msys64\ucrt64\bin\gcc.exe" -Executar
```

Se o PowerShell bloquear a execução de scripts:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Executar
```

Para apenas compilar, execute `./compilar.ps1` sem `-Executar`. Os executáveis
ficam em `bin/lfa.exe` e `bin/lfa_gui.exe`. O script ajusta o PATH apenas
durante sua execução e inicia o programa com a raiz do projeto como diretório
de trabalho.

### Linux

```sh
make
./bin/lfa
```

Execute o terminal a partir da raiz para que ele encontre `exemplos/`.
A interface gráfica e a validação integrada em PowerShell são destinadas ao Windows.

## Como usar o terminal

O menu principal apresenta as dez opções e `0` para sair. Nas opções que
recebem um autômato, o programa consulta a pasta `exemplos/` e exibe uma
lista numerada. Digite o número mostrado para escolher o arquivo.

Com os exemplos fornecidos, a ordem é:

| Número | Arquivo |
| --- | --- |
| 1 | `afd_a.json` |
| 2 | `afd_b.json` |
| 3 | `afd_incompleto.json` |
| 4 | `afd_minimizar.json` |
| 5 | `afn_lambda.json` |
| 6 | `afn_multiplos_iniciais.json` |

A lista é ordenada por nome e atualizada a cada seleção. Ao adicionar um
arquivo JSON em `exemplos/`, ele aparece automaticamente. A numeração pode
mudar; confira a lista exibida. Subpastas não são incluídas.

Também é possível informar diretamente um caminho, como
`saidas/afd_convertido.json`, para reutilizar um resultado. `0` ou Enter
cancelam a seleção de arquivo. Um número inválido solicita outra escolha.
Se a pasta estiver vazia ou ausente, o programa ainda permite caminhos externos.

### Converter e salvar um autômato

1. Escolha a opção **3** no menu principal.
2. Selecione o exemplo **6**, `afn_multiplos_iniciais.json`.
3. Confira o AFD apresentado em JSON.
4. Informe um caminho para salvar ou pressione Enter para continuar sem gravar.

Para organizar os arquivos produzidos, crie uma pasta local de saídas:

```powershell
New-Item -ItemType Directory -Path saidas -Force
```

Um destino possível é `saidas/afd_convertido.json`. O programa pede
confirmação antes de substituir um arquivo existente. A pasta de destino
precisa existir.

### Operações com dois autômatos

Escolha **6**, **7** ou **8** e selecione separadamente A e B. Por exemplo,
use o arquivo **1** para A e o arquivo **2** para B. A opção 8 calcula
**A − B**; inverter os operandos pode alterar o resultado.

### Testar palavras

Escolha **5**, selecione um autômato e informe uma palavra por vez.
Enter testa a palavra vazia; `:voltar` retorna ao menu principal.

Se o alfabeto contém símbolos de um caractere, digite a palavra sem
separadores, como `abba`. Se houver símbolos compostos, separe-os por espaços:
para o símbolo `ab`, a entrada `ab ab` representa duas ocorrências desse
símbolo. Um símbolo fora do alfabeto faz a palavra ser rejeitada.

### Exportar o último resultado

Escolha **10** para exibir e salvar o último autômato produzido pelas opções
1–4 ou 6–9. É possível gerar um resultado, deixar a gravação para depois e
exportá-lo durante a mesma sessão.

Consultas de palavras, cancelamentos e operações com erro preservam o último
resultado. Uma nova transformação bem-sucedida o substitui. Ao encerrar o
programa, o resultado em memória é descartado; salve-o para usá-lo em outra sessão.

## Interface gráfica

1. Use **Abrir A** para carregar o autômato principal.
2. Para união, intersecção ou subtração, use também **Abrir B**.
3. Selecione a operação e clique em **Executar**.
4. Confira o JSON e os diagramas.
5. Use **Salvar resultado** para exportar o autômato gerado.

A opção 5 usa o campo **Palavra**; deixe-o vazio para testar a palavra vazia.
A opção 10 recupera o JSON do último resultado. O botão **Limpar** descarta
as entradas e o resultado guardado. A seleção de arquivos na GUI usa os
diálogos do Windows, enquanto o terminal utiliza a lista numerada.

Os diagramas são desenhados em grade com rolagem. Estados finais têm círculo
duplo, e os iniciais recebem setas de entrada. Rótulos de transições
paralelas ou opostas podem se sobrepor.

## Formato JSON

Cada arquivo contém um autômato sob a chave `automato1`, com os cinco campos
obrigatórios abaixo:

```json
{ "automato1" : {
  "alfabeto": ["a", "b"],
  "estados": ["Q0", "Q1", "Q2"],
  "estados-finais": ["Q2"],
  "estados-iniciais": ["Q0"],
  "transicoes":[
    ["Q0", "Q1", "a"],
    ["Q1", "Q2", "b"],
    ["Q2", "Q2", "a"],
    ["Q2", "Q2", "b"]
  ]
} }
```

Cada transição contém exatamente **[origem, destino, símbolo]**, nessa ordem.
O escritor mantém a ordem dos campos apresentada e uma transição por linha.
O leitor aceita campos em outra ordem e espaços permitidos por JSON, mas
rejeita campos desconhecidos, chaves duplicadas, comentários, vírgulas finais
e referências a estados não declarados.

As strings utilizam UTF-8. Estados e símbolos diferenciam maiúsculas de
minúsculas. As listas são tratadas como conjuntos: entradas repetidas e
transições idênticas não são duplicadas. É necessário declarar pelo menos
um estado e um inicial; o conjunto de finais e o alfabeto podem estar vazios.

### Transições lambda

Lambda representa uma mudança de estado sem consumo de símbolo. Deve aparecer
no terceiro elemento da transição e não no alfabeto. São aceitos:

- `lambda`, `eps` e `epsilon`, sem distinguir maiúsculas e minúsculas;
- `λ`, `ε` e `e` minúsculo, por correspondência exata.

A opção 1 escreve `lambda`. Esses nomes são reservados e não representam
símbolos consumidos. O exemplo JSON fornecido para o trabalho não especifica
a notação de lambda; essa convenção deve ser compatível com a orientação do professor.

## Linguagens dos exemplos

Na tabela, ε representa a palavra vazia.

| Arquivo | Linguagem | Aceita | Rejeita |
| --- | --- | --- | --- |
| `afd_a.json` | Palavras sobre `{a,b}` terminadas em `a` | `a`, `ba`, `abba` | ε, `b`, `ab` |
| `afd_b.json` | Palavras sobre `{a,b}` com quantidade par de `b` | ε, `aaa`, `bb` | `b`, `ab`, `bbb` |
| `afd_incompleto.json` | Somente repetições de `a`, incluindo ε | ε, `a`, `aaaa` | `b`, `ab` |
| `afd_minimizar.json` | Uma ou mais ocorrências de `a` | `a`, `aa`, `aaaa` | ε; palavras com outro símbolo |
| `afn_lambda.json` | ε ou um `a` seguido de zero ou mais `b` | ε, `a`, `abbb` | `b`, `aa`, `aba` |
| `afn_multiplos_iniciais.json` | Todas as palavras não vazias sobre `{a,b}` | `a`, `b`, `abba` | ε |

`afd_minimizar.json` inclui estados equivalentes e um inacessível, permitindo
observar a redução de quatro estados para dois. `afd_incompleto.json` permite
conferir a criação do estado de erro antes do complemento.
`afn_multiplos_iniciais.json` já declara `INICIAL0`, para verificar que a
opção 1 escolha um nome novo sem colisão.

## Organização do código

| Caminho | Responsabilidade |
| --- | --- |
| `src/main.c` | Entrada do programa de terminal e configuração UTF-8 no Windows. |
| `src/comum/automato.*` | Estruturas, listas, transições, validação do modelo e cópia de autômatos. |
| `src/comum/util.*` | Alocação, buffers de texto, validação UTF-8 e mensagens de erro. |
| `src/comum/arquivos_json.*` | Leitura, serialização e gravação do contrato JSON. |
| `src/comum/operacoes_auxiliares.*` | Fecho lambda, validação/completação de AFDs e produto. |
| `src/comum/executar_operacao.*` | Encaminhamento de cada transformação para sua implementação. |
| `src/exercicio1/` a `src/exercicio10/` | Implementações das dez opções e seus cabeçalhos públicos. |
| `src/interface/menu.*` | Menu, consulta de palavras, gravação e estado da sessão. |
| `src/interface/arquivos_exemplos.*` | Listagem dos arquivos JSON para escolha por número. |
| `src/interface/grafica_windows.c` | Controles, eventos, diálogos e diagramas Win32. |
| `exemplos/` | Entradas para uso no programa. |
| `testes/` | Testes em C e entradas de regressão. |
| `testes/entradas/` | Par de autômatos utilizado pelo teste integrado. |
| `compilar.ps1` e `Makefile` | Compilação dos executáveis. |
| `validar_tudo.ps1` | Execução integrada dos testes, menu, arquivos e janela no Windows. |
| `.vscode/` | Tarefas de compilação, execução e testes no editor. |

### Modelo e memória

O tipo `Automato` reúne as listas de alfabeto, estados, iniciais e finais,
além de um vetor de `Transicao`. Cada transição armazena origem, destino e
símbolo como strings próprias. AFN e AFD compartilham esse modelo; as
validações de cada operação determinam se a entrada pode ser utilizada.

Os cabeçalhos `.h` apresentam os tipos e funções públicas, enquanto os `.c`
contêm as implementações. O núcleo recebe estruturas e não solicita dados
ao usuário. Terminal e GUI chamam os mesmos algoritmos.

Inicialize um autômato com `Automato a = {0};` e libere seus recursos com
`automato_liberar(&a)`. As transformações recebem saída inicializada e
diferente da entrada. Constroem um resultado temporário e só substituem a
saída ao concluir com sucesso. Use `automato_copiar` para obter uma cópia
independente: atribuir a estrutura diretamente copia ponteiros.

As funções retornam `1` em sucesso e `0` em erro, com detalhes em
`Erro.mensagem`. No teste de palavras, o retorno indica sucesso da consulta;
a aceitação é informada separadamente pelo parâmetro `aceita`.

### Algoritmos

- **Múltiplos iniciais:** cria um estado novo e transições lambda para os iniciais antigos.
- **Eliminação de lambda:** calcula fechos antes e depois do consumo e propaga a condição de final.
- **Conversão para AFD:** cada estado `D` representa um subconjunto do AFN. Explora os alcançáveis e inclui o conjunto vazio quando necessário para completar as transições.
- **Minimização:** completa o AFD, faz busca em largura para remover inacessíveis e marca pares distinguíveis. As classes equivalentes tornam-se estados `M`.
- **Simulação:** mantém os conjuntos ativos, expande lambda e avança um símbolo por vez; aceita se houver final ativo ao terminar a palavra.
- **União, intersecção e subtração:** completam os dois operandos sobre o alfabeto combinado e percorrem pares alcançáveis, nomeados `P`. A regra dos finais define a operação.
- **Complemento:** completa o AFD sobre seu próprio alfabeto e inverte os finais.
- **Exportação:** reutiliza o escritor JSON para o último resultado guardado pela interface.

Eliminar lambda não elimina necessariamente o não determinismo. Converter
para AFD não aplica minimização automática. O complemento é relativo ao
alfabeto declarado; símbolos externos continuam sendo rejeitados.

## Executar os testes

Suíte de algoritmos em C no Windows:

```powershell
.\compilar.ps1 -Testar
```

Teste integrado no Windows:

```powershell
.\validar_tudo.ps1
```

Parâmetros opcionais do teste integrado:

| Parâmetro | Finalidade |
| --- | --- |
| `-CompilerPath CAMINHO` | Define o compilador. |
| `-SemGUI` | Pula explicitamente a compilação e o teste da janela. |
| `-ComprimentoMaximo N` | Define a profundidade da enumeração externa de palavras, entre 0 e 10; padrão 8. |
| `-TimeoutSegundos N` | Define o limite por processo, entre 10 e 300 segundos; padrão 60. |

O teste integrado cria logs e saídas em uma nova pasta local de `relatorios/`.
O código de saída é 1 se houver falhas. Consulte também as etapas não
executadas, especialmente ao usar `-SemGUI`.

No Linux:

```sh
make testar
```

Os testes verificam equivalência por simulação independente, determinismo,
completude, minimalidade, JSON reutilizável, Unicode, palavra vazia,
entradas inválidas e preservação de resultados em erros. A seleção numérica
é exercitada com arquivos novos, nomes acentuados, pastas vazias e cancelamentos.
A aparência dos diagramas e os diálogos de arquivo da GUI exigem conferência manual.

Para executar ASan/UBSan em um ambiente com os runtimes necessários:

```sh
make sanitizar
```

## Arquivos gerados

`bin/`, `build/`, `relatorios/` e `saidas/` são ignorados pelo Git. Eles não
precisam ser enviados ao repositório: executáveis, logs e resultados podem ser
produzidos localmente. Os JSONs em `exemplos/` e `testes/` devem acompanhar os
fontes, pois são entradas do programa e da suíte de testes.

A configuração `.editorconfig` define convenções de edição e `.gitattributes`
normaliza as quebras de linha entre sistemas operacionais.
