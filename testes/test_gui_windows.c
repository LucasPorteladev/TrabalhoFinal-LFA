/* Testa somente a janela do processo criado aqui, sem tocar em outras janelas. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../src/comum/arquivos_json.h"
#include "../src/comum/operacoes_auxiliares.h"

typedef struct { DWORD pid; HWND janela, entrada, saida, palavra; } Controles;
static size_t verificacoes;

#define CONFERIR(condicao, mensagem) do { \
    ++verificacoes; \
    if (!(condicao)) { fprintf(stderr, "FALHA GUI: %s\n", (mensagem)); goto fim; } \
} while (0)

static BOOL CALLBACK encontrar_janela(HWND janela, LPARAM parametro)
{
    Controles *c = (Controles *)parametro;
    DWORD pid = 0;
    wchar_t classe[128];
    GetWindowThreadProcessId(janela, &pid);
    if (pid != c->pid) return TRUE;
    GetClassNameW(janela, classe, 128);
    if (!wcscmp(classe, L"LFA_PRINCIPAL")) { c->janela = janela; return FALSE; }
    return TRUE;
}

static BOOL CALLBACK encontrar_controles(HWND janela, LPARAM parametro)
{
    Controles *c = (Controles *)parametro;
    wchar_t classe[128];
    LONG estilo = GetWindowLongW(janela, GWL_STYLE);
    GetClassNameW(janela, classe, 128);
    if (lstrcmpiW(classe, L"Edit")) return TRUE;
    if (!(estilo & ES_MULTILINE)) c->palavra = janela;
    else if (estilo & ES_READONLY) c->saida = janela;
    else c->entrada = janela;
    return TRUE;
}

static int enviar(HWND janela, UINT mensagem, WPARAM wparam, LPARAM lparam, DWORD_PTR *resultado)
{
    DWORD_PTR descartado;
    return SendMessageTimeoutW(janela, mensagem, wparam, lparam,
        SMTO_ABORTIFHUNG | SMTO_BLOCK, 5000, resultado ? resultado : &descartado) != 0;
}

static int definir_texto(HWND janela, const char *texto)
{
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, texto, -1, NULL, 0), ok;
    wchar_t *amplo;
    if (!n) return 0;
    amplo = memoria_vetor(NULL, (size_t)n, sizeof *amplo);
    if (!amplo) return 0;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, texto, -1, amplo, n);
    ok = enviar(janela, WM_SETTEXT, 0, (LPARAM)amplo, NULL);
    free(amplo);
    return ok;
}

static char *obter_texto(HWND janela)
{
    DWORD_PTR tamanho = 0;
    wchar_t *amplo;
    char *texto = NULL;
    int n;
    if (!enviar(janela, WM_GETTEXTLENGTH, 0, 0, &tamanho) || tamanho > 1000000) return NULL;
    amplo = memoria_vetor(NULL, (size_t)tamanho + 1, sizeof *amplo);
    if (!amplo) return NULL;
    if (!enviar(janela, WM_GETTEXT, (WPARAM)tamanho + 1, (LPARAM)amplo, NULL)) goto fim;
    n = WideCharToMultiByte(CP_UTF8, 0, amplo, -1, NULL, 0, NULL, NULL);
    if (!n) goto fim;
    texto = malloc((size_t)n);
    if (texto) WideCharToMultiByte(CP_UTF8, 0, amplo, -1, texto, n, NULL, NULL);
fim:
    free(amplo);
    return texto;
}

static int carregar_editor(HWND editor, const char *pasta, const char *nome, Erro *erro)
{
    Buffer caminho = {0};
    Automato a = {0};
    char *json = NULL;
    int ok = buffer_adicionar(&caminho, pasta, erro) && buffer_adicionar(&caminho, "/", erro) &&
        buffer_adicionar(&caminho, nome, erro) && automato_carregar_json(caminho.dados, &a, erro) &&
        automato_escrever_json(&a, &json, erro) && definir_texto(editor, json);
    free(json); automato_liberar(&a); buffer_liberar(&caminho);
    return ok;
}

int wmain(int argc, wchar_t **argv)
{
    PROCESS_INFORMATION processo = {0};
    STARTUPINFOW inicio = {0};
    Controles controles = {0};
    Erro erro = {{0}};
    wchar_t *comando = NULL;
    char *pasta = NULL, *texto = NULL, *ultimo_json = NULL;
    Automato resultado = {0};
    HWND combo;
    DWORD_PTR quantidade = 0;
    size_t i;
    int ok = 0, n;
    const int opcoes[] = {1, 2, 3, 4, 9};
    const char *exemplos[] = {"afn_multiplos_iniciais.json", "afn_lambda.json", "afn_lambda.json",
                              "afd_minimizar.json", "afd_incompleto.json"};
    const char *palavras[] = {"a", "b", ""};
    const char *respostas[] = {"ACEITA", "REJEITADA", "REJEITADA"};
    CONFERIR(argc == 3, "Use test_gui.exe caminho_lfa_gui.exe pasta_exemplos.");
    comando = memoria_vetor(NULL, wcslen(argv[1]) + 3, sizeof *comando);
    CONFERIR(comando, "Memoria insuficiente.");
    swprintf(comando, wcslen(argv[1]) + 3, L"\"%ls\"", argv[1]);
    n = WideCharToMultiByte(CP_UTF8, 0, argv[2], -1, NULL, 0, NULL, NULL);
    CONFERIR(n > 0, "Caminho de exemplos invalido.");
    pasta = malloc((size_t)n);
    CONFERIR(pasta, "Memoria insuficiente.");
    WideCharToMultiByte(CP_UTF8, 0, argv[2], -1, pasta, n, NULL, NULL);
    inicio.cb = sizeof inicio; inicio.dwFlags = STARTF_USESHOWWINDOW; inicio.wShowWindow = SW_HIDE;
    CONFERIR(CreateProcessW(argv[1], comando, NULL, NULL, FALSE, 0, NULL, NULL, &inicio, &processo),
             "Nao foi possivel iniciar a GUI para teste.");
    controles.pid = processo.dwProcessId;
    for (i = 0; i < 200 && !controles.janela; ++i) {
        EnumWindows(encontrar_janela, (LPARAM)&controles);
        if (!controles.janela) Sleep(25);
    }
    CONFERIR(controles.janela, "Janela nao foi criada em cinco segundos.");
    for (i = 0; i < 200; ++i) {
        EnumChildWindows(controles.janela, encontrar_controles, (LPARAM)&controles);
        if (controles.entrada && controles.saida && controles.palavra && GetDlgItem(controles.janela, 6)) break;
        Sleep(25);
    }
    CONFERIR(controles.entrada && controles.saida && controles.palavra, "Controles da GUI nao encontrados.");
    combo = GetDlgItem(controles.janela, 6);
    CONFERIR(combo && enviar(combo, CB_GETCOUNT, 0, 0, &quantidade) && quantidade == 10,
             "O seletor deve conter as dez opcoes.");
    for (i = 0; i < sizeof opcoes / sizeof opcoes[0]; ++i) {
        size_t j;
        CONFERIR(carregar_editor(controles.entrada, pasta, exemplos[i], &erro), erro.mensagem);
        CONFERIR(enviar(combo, CB_SETCURSEL, (WPARAM)(opcoes[i] - 1), 0, NULL) &&
                 enviar(controles.janela, WM_COMMAND, 2, 0, NULL), "Falha ao executar operacao na GUI.");
        texto = obter_texto(controles.saida);
        CONFERIR(texto && automato_ler_json(texto, &resultado, &erro), "Resultado da GUI nao e JSON valido.");
        if (opcoes[i] == 1) CONFERIR(resultado.iniciais.quantidade == 1, "Opcao 1: inicial incorreto.");
        if (opcoes[i] == 2)
            for (j = 0; j < resultado.quantidade_transicoes; ++j)
                CONFERIR(!simbolo_lambda(resultado.transicoes[j].simbolo), "Opcao 2 deixou lambda.");
        if (opcoes[i] == 3) CONFERIR(afd_validar(&resultado, &erro), erro.mensagem);
        if (opcoes[i] == 4) CONFERIR(resultado.estados.quantidade == 2, "Opcao 4: minimo incorreto.");
        if (opcoes[i] == 9) CONFERIR(resultado.estados.quantidade == 2 &&
            lista_contem(&resultado.finais, "ERRO0"), "Opcao 9: complemento incorreto.");
        free(texto); texto = NULL; automato_liberar(&resultado);
    }
    ultimo_json = obter_texto(controles.saida);
    CONFERIR(ultimo_json, "Falha ao capturar ultimo JSON.");
    CONFERIR(carregar_editor(controles.entrada, pasta, "afd_a.json", &erro), erro.mensagem);
    CONFERIR(enviar(combo, CB_SETCURSEL, 4, 0, NULL), "Falha ao selecionar opcao 5.");
    for (i = 0; i < 3; ++i) {
        CONFERIR(definir_texto(controles.palavra, palavras[i]) &&
            enviar(controles.janela, WM_COMMAND, 2, 0, NULL), "Falha ao consultar palavra.");
        texto = obter_texto(controles.saida);
        CONFERIR(texto && !strcmp(texto, respostas[i]), "Consulta de palavra incorreta na GUI.");
        free(texto); texto = NULL;
    }
    CONFERIR(definir_texto(controles.entrada, "JSON invalido") &&
        enviar(combo, CB_SETCURSEL, 9, 0, NULL) &&
        enviar(controles.janela, WM_COMMAND, 2, 0, NULL), "Falha ao executar opcao 10.");
    texto = obter_texto(controles.saida);
    CONFERIR(texto && !strcmp(texto, ultimo_json), "Opcao 10 perdeu o ultimo resultado apos consultas.");
    free(texto); texto = NULL;
    CONFERIR(enviar(controles.janela, WM_COMMAND, 3, 0, NULL), "Falha no botao Limpar.");
    texto = obter_texto(controles.entrada);
    CONFERIR(texto && !*texto, "Entrada nao foi limpa.");
    free(texto); texto = obter_texto(controles.saida);
    CONFERIR(texto && !*texto, "Resultado nao foi limpo.");
    free(texto); texto = NULL;
    CONFERIR(enviar(controles.janela, WM_COMMAND, 2, 0, NULL), "Falha na opcao 10 sem resultado.");
    texto = obter_texto(controles.saida);
    CONFERIR(texto && strstr(texto, "Nenhum automato gerado"), "Limpar nao apagou o ultimo resultado.");
    printf("SUCESSO GUI: %zu verificacoes; seletor 1-10; execucao 1,2,3,4,5,9,10; limpeza.\n", verificacoes);
    puts("MANUAL: dialogos Abrir A, Abrir B, Salvar e aparencia dos diagramas nao foram automatizados.");
    ok = 1;
fim:
    if (processo.hProcess) {
        if (controles.janela) PostMessageW(controles.janela, WM_CLOSE, 0, 0);
        if (WaitForSingleObject(processo.hProcess, 5000) == WAIT_TIMEOUT) {
            TerminateProcess(processo.hProcess, 1);
            WaitForSingleObject(processo.hProcess, 5000);
        }
        CloseHandle(processo.hThread); CloseHandle(processo.hProcess);
    }
    free(comando); free(pasta); free(texto); free(ultimo_json); automato_liberar(&resultado);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
