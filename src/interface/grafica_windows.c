#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../comum/arquivos_json.h"
#include "../comum/executar_operacao.h"
#include "../exercicio5/testar_palavras.h"
#include "../exercicio10/gerar_json.h"

enum { BOTAO_ABRIR = 1, BOTAO_CONVERTER, BOTAO_LIMPAR, BOTAO_SALVAR, BOTAO_ABRIR_B, LISTA_OPERACOES };
static HWND entrada, resultado, diagrama_afn, diagrama_afd;
static HWND rotulo_entrada, rotulo_resultado, rotulo_afn, rotulo_afd;
static HWND operacoes, palavra, rotulo_palavra, rotulo_b;
static Automato afn, afd, segundo, ultimo;

static wchar_t *para_amplo(const char *texto)
{
    int tamanho = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, texto, -1, NULL, 0);
    wchar_t *amplo;
    if (!tamanho) return NULL;
    amplo = memoria_vetor(NULL, (size_t)tamanho, sizeof *amplo);
    if (amplo) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, texto, -1, amplo, tamanho);
    return amplo;
}

static char *para_utf8(const wchar_t *texto)
{
    int tamanho = WideCharToMultiByte(CP_UTF8, 0, texto, -1, NULL, 0, NULL, NULL);
    char *utf8 = tamanho ? malloc((size_t)tamanho) : NULL;
    if (utf8) WideCharToMultiByte(CP_UTF8, 0, texto, -1, utf8, tamanho, NULL, NULL);
    return utf8;
}

static void mensagem(HWND janela, const char *texto)
{
    wchar_t *amplo = para_amplo(texto);
    MessageBoxW(janela, amplo ? amplo : L"Erro de memoria ou UTF-8.", L"Trabalho LFA", MB_OK | MB_ICONINFORMATION);
    free(amplo);
}

static int mostrar_texto(HWND controle, const char *texto)
{
    Buffer linhas = {0};
    const char *p;
    wchar_t *amplo;
    /* O EDIT nativo usa CRLF; os arquivos continuam com quebras JSON normais. */
    for (p = texto; *p; ++p) {
        if (*p == '\n' && (p == texto || p[-1] != '\r'))
            if (!buffer_caractere(&linhas, '\r', NULL)) { buffer_liberar(&linhas); return 0; }
        if (!buffer_caractere(&linhas, *p, NULL)) { buffer_liberar(&linhas); return 0; }
    }
    amplo = para_amplo(linhas.dados ? linhas.dados : "");
    buffer_liberar(&linhas);
    if (!amplo) return 0;
    SetWindowTextW(controle, amplo);
    free(amplo);
    return 1;
}

static char *ler_editor(HWND editor)
{
    int tamanho = GetWindowTextLengthW(editor);
    wchar_t *amplo = memoria_vetor(NULL, (size_t)tamanho + 1, sizeof *amplo);
    char *utf8;
    if (!amplo) return NULL;
    GetWindowTextW(editor, amplo, tamanho + 1);
    utf8 = para_utf8(amplo);
    free(amplo);
    return utf8;
}

static void limpar_diagramas(void)
{
    automato_liberar(&afn);
    automato_liberar(&afd);
    InvalidateRect(diagrama_afn, NULL, TRUE);
    InvalidateRect(diagrama_afd, NULL, TRUE);
}

static void converter(HWND janela)
{
    Erro erro = {{0}};
    int opcao = (int)SendMessageW(operacoes, CB_GETCURSEL, 0, 0) + 1;
    char *texto, *json = NULL;
    if (opcao == 10) {
        if (!gerar_json_automato(&ultimo, &json, &erro)) mostrar_texto(resultado, erro.mensagem);
        else if (!automato_copiar(&ultimo, &afd, &erro)) mensagem(janela, erro.mensagem);
        else mostrar_texto(resultado, json);
        free(json);
        InvalidateRect(diagrama_afd, NULL, TRUE);
        return;
    }
    texto = ler_editor(entrada);
    limpar_diagramas();
    SetWindowTextW(resultado, L"");
    if (!texto) { mensagem(janela, "Memoria insuficiente."); return; }
    if (!automato_ler_json(texto, &afn, &erro)) {
        limpar_diagramas();
        mensagem(janela, erro.mensagem);
    } else if (opcao == 5) {
        int aceita;
        char *consulta = ler_editor(palavra);
        if (!consulta) mensagem(janela, "Memoria insuficiente.");
        else if (!testar_palavra(&afn, consulta, &aceita, &erro)) mensagem(janela, erro.mensagem);
        else SetWindowTextW(resultado, aceita ? L"ACEITA" : L"REJEITADA");
        free(consulta);
    } else if (!executar_operacao(opcao, &afn, segundo.estados.quantidade ? &segundo : NULL, &afd, &erro) ||
               !automato_escrever_json(&afd, &json, &erro) || !automato_copiar(&afd, &ultimo, &erro)) {
        mensagem(janela, erro.mensagem);
    } else if (!mostrar_texto(resultado, json)) mensagem(janela, "Falha ao exibir resultado.");
    free(texto); free(json);
    InvalidateRect(diagrama_afn, NULL, TRUE);
    InvalidateRect(diagrama_afd, NULL, TRUE);
}

static void selecionar_arquivo(HWND janela, int tipo)
{
    wchar_t caminho[32768] = {0};
    OPENFILENAMEW dialogo;
    Erro erro = {{0}};
    char *utf8;
    int salvar = tipo == 1;
    if (salvar && !ultimo.estados.quantidade) { mensagem(janela, "Execute uma operacao que gere automato antes de salvar."); return; }
    memset(&dialogo, 0, sizeof dialogo);
    dialogo.lStructSize = sizeof dialogo;
    dialogo.hwndOwner = janela;
    dialogo.lpstrFilter = L"Automatos JSON (*.json)\0*.json\0\0";
    dialogo.lpstrFile = caminho;
    dialogo.nMaxFile = (DWORD)(sizeof caminho / sizeof caminho[0]);
    dialogo.lpstrDefExt = L"json";
    dialogo.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                    (salvar ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(salvar ? GetSaveFileNameW(&dialogo) : GetOpenFileNameW(&dialogo))) return;
    utf8 = para_utf8(caminho);
    if (!utf8) { mensagem(janela, "Memoria insuficiente."); return; }
    if (salvar) {
        if (!salvar_json_gerado(&ultimo, utf8, &erro)) mensagem(janela, erro.mensagem);
    } else {
        Automato carregado = {0};
        char *json = NULL;
        if (!automato_carregar_json(utf8, &carregado, &erro) ||
            !automato_escrever_json(&carregado, &json, &erro)) mensagem(janela, erro.mensagem);
        else if (tipo == 2) {
            automato_liberar(&segundo);
            segundo = carregado;
            automato_inicializar(&carregado);
            SetWindowTextW(rotulo_b, caminho);
        } else {
            limpar_diagramas();
            SetWindowTextW(resultado, L"");
            mostrar_texto(entrada, json);
        }
        free(json);
        automato_liberar(&carregado);
    }
    free(utf8);
}

static void texto_diagrama(HDC tela, int x, int y, const char *texto, int centralizado)
{
    wchar_t *amplo = para_amplo(texto);
    SIZE tamanho;
    if (!amplo) return;
    GetTextExtentPoint32W(tela, amplo, (int)wcslen(amplo), &tamanho);
    TextOutW(tela, x - (centralizado ? tamanho.cx / 2 : 0), y - tamanho.cy / 2,
             amplo, (int)wcslen(amplo));
    free(amplo);
}

static int posicao_estado(const Automato *a, const char *nome)
{
    size_t i;
    for (i = 0; i < a->estados.quantidade; ++i)
        if (!strcmp(a->estados.itens[i], nome)) return (int)i;
    return -1;
}

static void seta(HDC tela, int x1, int y1, int x2, int y2)
{
    double angulo = atan2((double)(y2 - y1), (double)(x2 - x1));
    const double abertura = 0.5;
    MoveToEx(tela, x1, y1, NULL); LineTo(tela, x2, y2);
    LineTo(tela, x2 - (int)(9 * cos(angulo - abertura)), y2 - (int)(9 * sin(angulo - abertura)));
    MoveToEx(tela, x2, y2, NULL);
    LineTo(tela, x2 - (int)(9 * cos(angulo + abertura)), y2 - (int)(9 * sin(angulo + abertura)));
}

static void desenhar(HDC tela, const Automato *a)
{
    size_t i;
    HBRUSH branco = (HBRUSH)GetStockObject(WHITE_BRUSH), amarelo = CreateSolidBrush(RGB(255, 235, 130));
    HGDIOBJ anterior = SelectObject(tela, branco);
    SelectObject(tela, GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(tela, TRANSPARENT);
    if (!a->estados.quantidade) texto_diagrama(tela, 15, 25, "Converta um automato para exibir.", 0);
    for (i = 0; i < a->quantidade_transicoes; ++i) {
        const Transicao *t = &a->transicoes[i];
        int origem = posicao_estado(a, t->origem), destino = posicao_estado(a, t->destino);
        int x1, y1, x2, y2;
        double angulo;
        if (origem < 0 || destino < 0) continue;
        x1 = 65 + (origem % 4) * 135; y1 = 65 + (origem / 4) * 100;
        x2 = 65 + (destino % 4) * 135; y2 = 65 + (destino / 4) * 100;
        if (origem == destino) {
            Ellipse(tela, x1 - 15, y1 - 53, x1 + 15, y1 - 20);
            seta(tela, x1 + 15, y1 - 37, x1 + 9, y1 - 22);
            texto_diagrama(tela, x1 + 23, y1 - 45, t->simbolo, 0);
        } else {
            angulo = atan2((double)(y2 - y1), (double)(x2 - x1));
            seta(tela, x1 + (int)(22 * cos(angulo)), y1 + (int)(22 * sin(angulo)),
                 x2 - (int)(22 * cos(angulo)), y2 - (int)(22 * sin(angulo)));
            texto_diagrama(tela, (x1 + x2) / 2, (y1 + y2) / 2 - 12, t->simbolo, 1);
        }
    }
    for (i = 0; i < a->estados.quantidade; ++i) {
        int x = 65 + (int)(i % 4) * 135, y = 65 + (int)(i / 4) * 100;
        int final = lista_contem(&a->finais, a->estados.itens[i]);
        SelectObject(tela, final ? amarelo : branco);
        Ellipse(tela, x - 22, y - 22, x + 22, y + 22);
        if (final) Ellipse(tela, x - 18, y - 18, x + 18, y + 18);
        if (lista_contem(&a->iniciais, a->estados.itens[i])) seta(tela, x - 47, y, x - 24, y);
        texto_diagrama(tela, x, y, a->estados.itens[i], 1);
    }
    SelectObject(tela, anterior);
    DeleteObject(amarelo);
}

static LRESULT CALLBACK procedimento_diagrama(HWND janela, UINT evento, WPARAM wparam, LPARAM lparam)
{
    Automato *a = (Automato *)GetWindowLongPtrW(janela, GWLP_USERDATA);
    if (evento == WM_CREATE) {
        CREATESTRUCTW *criacao = (CREATESTRUCTW *)lparam;
        SetWindowLongPtrW(janela, GWLP_USERDATA, (LONG_PTR)criacao->lpCreateParams);
        return 0;
    }
    if (evento == WM_VSCROLL || evento == WM_HSCROLL) {
        int eixo = evento == WM_VSCROLL ? SB_VERT : SB_HORZ;
        SCROLLINFO info = {0};
        info.cbSize = sizeof info; info.fMask = SIF_ALL;
        GetScrollInfo(janela, eixo, &info);
        switch (LOWORD(wparam)) {
        case SB_LINEUP: info.nPos -= 25; break;
        case SB_LINEDOWN: info.nPos += 25; break;
        case SB_PAGEUP: info.nPos -= (int)info.nPage; break;
        case SB_PAGEDOWN: info.nPos += (int)info.nPage; break;
        case SB_THUMBTRACK: info.nPos = info.nTrackPos; break;
        default: break;
        }
        info.fMask = SIF_POS;
        SetScrollInfo(janela, eixo, &info, TRUE);
        InvalidateRect(janela, NULL, TRUE);
        return 0;
    }
    if (evento == WM_PAINT) {
        PAINTSTRUCT pintura;
        RECT area;
        HDC tela = BeginPaint(janela, &pintura);
        SCROLLINFO info = {0};
        GetClientRect(janela, &area);
        FillRect(tela, &area, (HBRUSH)GetStockObject(WHITE_BRUSH));
        info.cbSize = sizeof info; info.fMask = SIF_RANGE | SIF_PAGE;
        info.nMin = 0; info.nMax = a ? 100 + (int)((a->estados.quantidade + 3) / 4) * 100 : 0;
        info.nPage = (UINT)area.bottom; SetScrollInfo(janela, SB_VERT, &info, TRUE);
        info.nMax = 560; info.nPage = (UINT)area.right; SetScrollInfo(janela, SB_HORZ, &info, TRUE);
        SetViewportOrgEx(tela, -GetScrollPos(janela, SB_HORZ), -GetScrollPos(janela, SB_VERT), NULL);
        if (a) desenhar(tela, a);
        EndPaint(janela, &pintura);
        return 0;
    }
    return DefWindowProcW(janela, evento, wparam, lparam);
}

static HWND controle(HWND pai, const wchar_t *classe, const wchar_t *texto, DWORD estilo, int id)
{
    HWND filho = CreateWindowExW(0, classe, texto, WS_CHILD | WS_VISIBLE | estilo,
                                0, 0, 0, 0, pai, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(filho, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return filho;
}

static LRESULT CALLBACK procedimento_janela(HWND janela, UINT evento, WPARAM wparam, LPARAM lparam)
{
    switch (evento) {
    case WM_GETMINMAXINFO: {
        MINMAXINFO *limites = (MINMAXINFO *)lparam;
        limites->ptMinTrackSize.x = 1000;
        limites->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_CREATE: {
        HINSTANCE instancia = ((CREATESTRUCTW *)lparam)->hInstance;
        const wchar_t *nomes[] = {
            L"1 - Multiplos iniciais para AFN-Lambda", L"2 - Eliminar lambda", L"3 - AFN para AFD",
            L"4 - Minimizar AFD", L"5 - Testar palavra", L"6 - Uniao A e B", L"7 - Interseccao A e B",
            L"8 - Subtracao A - B", L"9 - Complemento de A", L"10 - Gerar JSON do ultimo resultado"
        };
        size_t i;
        controle(janela, L"BUTTON", L"Abrir A", BS_PUSHBUTTON, BOTAO_ABRIR);
        controle(janela, L"BUTTON", L"Abrir B", BS_PUSHBUTTON, BOTAO_ABRIR_B);
        controle(janela, L"BUTTON", L"Executar", BS_PUSHBUTTON, BOTAO_CONVERTER);
        controle(janela, L"BUTTON", L"Limpar", BS_PUSHBUTTON, BOTAO_LIMPAR);
        controle(janela, L"BUTTON", L"Salvar resultado", BS_PUSHBUTTON, BOTAO_SALVAR);
        operacoes = controle(janela, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, LISTA_OPERACOES);
        for (i = 0; i < sizeof nomes / sizeof nomes[0]; ++i)
            SendMessageW(operacoes, CB_ADDSTRING, 0, (LPARAM)nomes[i]);
        SendMessageW(operacoes, CB_SETCURSEL, 2, 0);
        rotulo_palavra = controle(janela, L"STATIC", L"Palavra (opcao 5):", 0, 0);
        palavra = controle(janela, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 0);
        rotulo_b = controle(janela, L"STATIC", L"B: nenhum arquivo carregado", 0, 0);
        rotulo_entrada = controle(janela, L"STATIC", L"Automato A (JSON)", 0, 0);
        rotulo_resultado = controle(janela, L"STATIC", L"Resultado JSON", 0, 0);
        rotulo_afn = controle(janela, L"STATIC", L"Diagrama de A", 0, 0);
        rotulo_afd = controle(janela, L"STATIC", L"Diagrama do resultado", 0, 0);
        entrada = controle(janela, L"EDIT", L"", WS_BORDER | WS_VSCROLL | WS_HSCROLL |
                   ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN, 0);
        resultado = controle(janela, L"EDIT", L"", WS_BORDER | WS_VSCROLL | WS_HSCROLL |
                   ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_READONLY, 0);
        SendMessageW(entrada, EM_SETLIMITTEXT, 1000000, 0);
        SendMessageW(resultado, EM_SETLIMITTEXT, 1000000, 0);
        diagrama_afn = CreateWindowExW(WS_EX_CLIENTEDGE, L"LFA_DIAGRAMA", L"", WS_CHILD | WS_VISIBLE |
            WS_VSCROLL | WS_HSCROLL, 0,0,0,0, janela, NULL, instancia, &afn);
        diagrama_afd = CreateWindowExW(WS_EX_CLIENTEDGE, L"LFA_DIAGRAMA", L"", WS_CHILD | WS_VISIBLE |
            WS_VSCROLL | WS_HSCROLL, 0,0,0,0, janela, NULL, instancia, &afd);
        SetWindowTextW(entrada, L"{ \"automato1\" : {\r\n  \"alfabeto\": [\"a\", \"b\"],\r\n"
            L"  \"estados\": [\"Q0\", \"Q1\", \"Q2\"],\r\n  \"estados-finais\": [\"Q2\"],\r\n"
            L"  \"estados-iniciais\": [\"Q0\"],\r\n  \"transicoes\": [\r\n"
            L"    [\"Q0\", \"Q1\", \"a\"], [\"Q1\", \"Q2\", \"b\"]\r\n  ]\r\n} }");
        return 0;
    }
    case WM_SIZE: {
        int largura = LOWORD(lparam), altura = HIWORD(lparam), esquerda = largura / 2 - 15;
        int direita = esquerda + 25, metade = (altura - 130) / 2;
        if (metade < 50) metade = 50;
        MoveWindow(GetDlgItem(janela, BOTAO_ABRIR), 10, 10, 100, 30, TRUE);
        MoveWindow(GetDlgItem(janela, BOTAO_ABRIR_B), 120, 10, 100, 30, TRUE);
        MoveWindow(operacoes, 230, 10, 300, 300, TRUE);
        MoveWindow(GetDlgItem(janela, BOTAO_CONVERTER), 540, 10, 100, 30, TRUE);
        MoveWindow(GetDlgItem(janela, BOTAO_LIMPAR), 650, 10, 80, 30, TRUE);
        MoveWindow(GetDlgItem(janela, BOTAO_SALVAR), 740, 10, 130, 30, TRUE);
        MoveWindow(rotulo_palavra, 10, 52, 145, 20, TRUE);
        MoveWindow(palavra, 160, 48, esquerda - 150, 25, TRUE);
        MoveWindow(rotulo_b, direita, 52, esquerda, 20, TRUE);
        MoveWindow(rotulo_entrada, 10, 85, esquerda, 20, TRUE);
        MoveWindow(entrada, 10, 108, esquerda, metade - 10, TRUE);
        MoveWindow(rotulo_resultado, 10, 110 + metade, esquerda, 20, TRUE);
        MoveWindow(resultado, 10, 133 + metade, esquerda, metade - 18, TRUE);
        MoveWindow(rotulo_afn, direita, 85, esquerda, 20, TRUE);
        MoveWindow(diagrama_afn, direita, 108, esquerda, metade - 10, TRUE);
        MoveWindow(rotulo_afd, direita, 110 + metade, esquerda, 20, TRUE);
        MoveWindow(diagrama_afd, direita, 133 + metade, esquerda, metade - 18, TRUE);
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case BOTAO_ABRIR: selecionar_arquivo(janela, 0); break;
        case BOTAO_ABRIR_B: selecionar_arquivo(janela, 2); break;
        case BOTAO_CONVERTER: converter(janela); break;
        case BOTAO_SALVAR: selecionar_arquivo(janela, 1); break;
        case BOTAO_LIMPAR:
            limpar_diagramas(); automato_liberar(&segundo); automato_liberar(&ultimo);
            SetWindowTextW(entrada, L""); SetWindowTextW(resultado, L""); SetWindowTextW(palavra, L"");
            SetWindowTextW(rotulo_b, L"B: nenhum arquivo carregado"); break;
        default: break;
        }
        return 0;
    case WM_DESTROY:
        automato_liberar(&afn); automato_liberar(&afd); automato_liberar(&segundo);
        automato_liberar(&ultimo); PostQuitMessage(0); return 0;
    default: return DefWindowProcW(janela, evento, wparam, lparam);
    }
}

int WINAPI WinMain(HINSTANCE instancia, HINSTANCE anterior, LPSTR comando, int exibir)
{
    WNDCLASSW classe = {0};
    HWND janela;
    MSG evento;
    int status;
    (void)anterior; (void)comando;
    classe.hInstance = instancia;
    classe.lpfnWndProc = procedimento_diagrama;
    classe.lpszClassName = L"LFA_DIAGRAMA";
    classe.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&classe)) return 1;
    classe.lpfnWndProc = procedimento_janela;
    classe.lpszClassName = L"LFA_PRINCIPAL";
    classe.hbrBackground = (HBRUSH)(INT_PTR)(COLOR_BTNFACE + 1);
    if (!RegisterClassW(&classe)) return 1;
    janela = CreateWindowExW(0, classe.lpszClassName, L"Trabalho LFA - Operacoes com automatos em C",
                            WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1220, 760,
                            NULL, NULL, instancia, NULL);
    if (!janela) return 1;
    ShowWindow(janela, exibir);
    while ((status = GetMessageW(&evento, NULL, 0, 0)) > 0) {
        TranslateMessage(&evento); DispatchMessageW(&evento);
    }
    return status < 0 ? 1 : (int)evento.wParam;
}
