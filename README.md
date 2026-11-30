# Trabalho Final de LFA

Simulador de autômatos finitos com dez operações implementadas em C11.
O menu do terminal e o laboratório HTML usam o mesmo código C e leem
arquivos JSON da pasta `entradas/`.

O clone já contém `entradas/`, `bin/` e `saidas/`. Os comandos
abaixo compilam o executável de cada modo para o seu sistema. O Git
ignora os executáveis em `bin/` e os JSONs gerados em `saidas/`.

## Executar no Windows

Abra o PowerShell na raiz do repositório, na pasta que contém
`compilar.ps1`, `src/` e `entradas/`.

### Preparar o ambiente

- Para os dois modos, instale um compilador C11. No Windows x64, uma opção
  é instalar o MSYS2 e abrir **MSYS2 UCRT64** para instalar o GCC.
  [Guia de instalação do MSYS2](https://www.msys2.org/)

  ```sh
  pacman -S mingw-w64-ucrt-x86_64-gcc
  ```

- Para o laboratório HTML, instale também o Python 3.10 ou superior.
  Em um novo PowerShell, verifique a instalação com `python --version`.
  [Instalador do Python para Windows](https://www.python.org/downloads/windows/)

O script procura o GCC no `PATH` e nas instalações usuais na unidade do
Windows. Para usar outro local, acrescente `-CompilerPath` ao comando
com o caminho do seu compilador, como `"..\ferramentas\bin\gcc.exe"`.

### Menu pelo terminal

```powershell
.\compilar.ps1 -Executar
```
ou 

```powershell
.\compilar.ps1 -CompilerPath C:\msys64\ucrt64\bin\gcc.exe -Executar
```
Caso o gcc não seja encontrado.

O comando compila e abre o menu. Para abrir novamente o executável já
compilado, rode `.\bin\lfa.exe` na raiz.

### Laboratório HTML

```powershell
.\compilar.ps1 -Web -Executar
```

O comando compila o motor em C e inicia o servidor local em Python. Acesse
o endereço exibido no PowerShell e mantenha o terminal aberto durante o uso.
Pressione **Ctrl+C** para encerrar. [Abrir o laboratório](http://127.0.0.1:8000)

### Se o PowerShell bloquear o script

Use o comando correspondente ao modo escolhido.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Executar
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Web -Executar
```

## Executar no Linux

Com GCC e Make instalados, execute na raiz do repositório. O menu fica
disponível em `./bin/lfa`.

```sh
make
./bin/lfa
```

Para o laboratório HTML, instale também o Python 3.10 ou superior,
execute `make web` e abra o endereço indicado no terminal.
[Abrir o laboratório](http://127.0.0.1:8000)

## Usar outra porta

Se a porta 8000 estiver em uso, compile o motor com
`.\compilar.ps1 -Web` no Windows ou `make bin/lfa_lote` no Linux.
Na raiz, execute `python web/servidor.py --porta 8080` no Windows ou
`python3 web/servidor.py --porta 8080` no Linux e abra
[o laboratório na porta 8080](http://127.0.0.1:8080).

## Usar o simulador

### Terminal

1. Coloque seus arquivos JSON em `entradas/` e escolha uma operação no
   menu.
2. Digite o número exibido ao lado do arquivo, o nome com ou sem
   `.json` ou um caminho para um arquivo de outra pasta, como `..\outro.json`.
   Use **0** ou **Enter** no seletor para cancelar.
3. Depois de gerar um autômato, informe o nome do JSON para gravá-lo em
   `saidas/` ou pressione **Enter** para voltar ao menu. A opção **10**
   recupera e oferece salvar o último resultado gerado na sessão.
   A opção **0** encerra o programa.

### Laboratório HTML

1. Selecione uma operação e escolha o **Autômato A** no menu de arquivos.
   Você também pode usar **Carregar JSON** ou **Editar JSON**. Para incluir
   no seletor um arquivo novo de `entradas/`, recarregue a página.
2. Preencha o **Autômato B** quando a operação solicitar dois autômatos.
   Clique em **Executar operação**.
3. Use **Exibir** para alternar entre A, B e Resultado. As abas **Diagrama**,
   **Transições** e **JSON** mostram o autômato selecionado. Para autômatos
   acima de 48 estados, consulte **Transições** e **JSON**.
4. Use **Salvar JSON** para nomear e gravar o autômato exibido em
   `saidas/`. **Baixar JSON** envia uma cópia ao destino de downloads do
   navegador, e **Usar como A** permite reutilizar o autômato.

### Pasta de saídas

Os dois modos gravam na pasta `saidas/` da raiz do projeto. Se ela
estiver ausente, o programa a recria ao salvar. Informe só o nome do
arquivo. Por exemplo, `uniao` gera `saidas/uniao.json`. Arquivos com
o mesmo nome só são substituídos após confirmação.

- As operações entre dois AFDs podem ser testadas com os exemplos
  [`afd_a.json`](entradas/afd_a.json) e [`afd_b.json`](entradas/afd_b.json).
- As opções 1 a 3 podem ser testadas com o AFN que tem dois estados iniciais
  e transições λ. [`ramificacoes_lambda.json`](entradas/ramificacoes_lambda.json)

## Operações

| Opção | O que faz | Entrada |
| --- | --- | --- |
| 1 | Unifica os estados iniciais criando um inicial com transições λ. | Um autômato |
| 2 | Elimina as transições λ e preserva a linguagem. | Um autômato |
| 3 | Converte um AFN, inclusive com λ, em um AFD completo. | Um autômato |
| 4 | Minimiza um AFD. | Um AFD |
| 5 | Diz se o autômato aceita ou rejeita a palavra. | Um autômato e uma palavra |
| 6 | Calcula a união das linguagens de A e B. | Dois AFDs |
| 7 | Calcula a intersecção das linguagens de A e B. | Dois AFDs |
| 8 | Calcula a diferença A − B. | Dois AFDs |
| 9 | Calcula o complemento sobre o alfabeto de A. | Um AFD |
| 10 | Exporta o último autômato gerado na sessão ou aba atual. | Resultado de uma operação anterior |

Um AFD tem um único estado inicial, nenhuma transição λ e no máximo
um destino por estado e símbolo. O programa completa transições ausentes
quando a operação exige. As opções 6 a 8 usam a união dos alfabetos.

Na opção **5**, digite a palavra, como `abba`, ou deixe o campo vazio
para testar λ. Para informar símbolos compostos ou com espaços,
use **Lista JSON de símbolos** no laboratório ou o prefixo `:json `
no terminal. Por exemplo, `["a b"]` testa um símbolo e `["a", "b"]`
testa dois. No terminal, digite `:voltar` para retornar ao menu.

## Formato dos autômatos

Salve um objeto JSON em UTF-8 com a chave `automato1` e os cinco campos
do exemplo. As chaves podem vir em qualquer ordem. Em cada transição,
use a ordem `[origem, destino, símbolo]`. O exemplo aceita `a` repetido
uma ou mais vezes.

```json
{
  "automato1": {
    "alfabeto": ["a"],
    "estados": ["Q0", "Q1"],
    "estados-finais": ["Q1"],
    "estados-iniciais": ["Q0"],
    "transicoes": [
      ["Q0", "Q1", "a"],
      ["Q1", "Q1", "a"]
    ]
  }
}
```

Declare ao menos um estado e um inicial. Use somente estados e símbolos
declarados nas transições. Para uma transição vazia, use `lambda`, `eps`
ou `epsilon` em qualquer combinação de maiúsculas e minúsculas, ou
exatamente `λ`, `ε` ou `e`. Esses rótulos são reservados para transições
vazias. O campo opcional `descricao` aceita um texto informativo.

## Estrutura

| Caminho | Conteúdo |
| --- | --- |
| `src/comum/` | Modelo de autômatos, leitor JSON e rotinas compartilhadas. |
| `src/exercicio1/` a `src/exercicio10/` | Implementação das operações. |
| `src/interface/` | Menu do terminal e adaptador C do laboratório. |
| `web/` | Servidor em Python e interface HTML, CSS e JavaScript. |
| `entradas/` | Exemplos e pasta para os JSONs do usuário. |
| `bin/` | Executáveis compilados por `compilar.ps1` ou `make`. |
| `saidas/` | JSONs gravados pelo terminal ou pelo laboratório. |
