#include "arquivos_json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

typedef struct { const char *inicio, *atual; Erro *erro; } LeitorJSON;

/* Associa o erro à posição em bytes no JSON. */
static int falhar(LeitorJSON *leitor, const char *mensagem)
{
    return erro_definir(leitor->erro, "JSON, byte %zu: %s",
                        (size_t)(leitor->atual - leitor->inicio), mensagem);
}

/* Avança pelos caracteres de espaço permitidos entre os elementos do JSON. */
static void espacos(LeitorJSON *leitor)
{
    while (*leitor->atual && strchr(" \t\r\n", *leitor->atual)) ++leitor->atual;
}

/* Consome o delimitador se ele for o próximo caractere depois dos espaços. */
static int aceitar(LeitorJSON *leitor, char esperado)
{
    espacos(leitor);
    if (*leitor->atual != esperado) return 0;
    ++leitor->atual;
    return 1;
}

/* Exige um delimitador e registra sua posição esperada em caso de erro. */
static int exigir(LeitorJSON *leitor, char esperado)
{
    if (aceitar(leitor, esperado)) return 1;
    return erro_definir(leitor->erro, "JSON, byte %zu: esperado '%c'.",
                        (size_t)(leitor->atual - leitor->inicio), esperado);
}

/* Lê os quatro dígitos hexadecimais de um escape Unicode. */
static int hexadecimal4(LeitorJSON *leitor, unsigned *valor)
{
    int i;
    *valor = 0;
    for (i = 0; i < 4; ++i) {
        unsigned char c = (unsigned char)*leitor->atual;
        unsigned digito;
        if (c >= '0' && c <= '9') digito = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') digito = (unsigned)(c - 'a') + 10;
        else if (c >= 'A' && c <= 'F') digito = (unsigned)(c - 'A') + 10;
        else return falhar(leitor, "Escape Unicode deve ter quatro digitos hexadecimais.");
        *valor = *valor * 16 + digito;
        ++leitor->atual;
    }
    return 1;
}

/* Codifica o ponto de código em UTF-8 e o acrescenta ao texto lido. */
static int adicionar_unicode(Buffer *buffer, unsigned codigo, Erro *erro)
{
    char bytes[5] = {0};
    if (!codigo) return erro_definir(erro, "U+0000 nao e permitido em nomes ou simbolos.");
    if (codigo <= 0x7F) bytes[0] = (char)codigo;
    else if (codigo <= 0x7FF) {
        bytes[0] = (char)(0xC0 | (codigo >> 6));
        bytes[1] = (char)(0x80 | (codigo & 0x3F));
    } else if (codigo <= 0xFFFF) {
        bytes[0] = (char)(0xE0 | (codigo >> 12));
        bytes[1] = (char)(0x80 | ((codigo >> 6) & 0x3F));
        bytes[2] = (char)(0x80 | (codigo & 0x3F));
    } else {
        bytes[0] = (char)(0xF0 | (codigo >> 18));
        bytes[1] = (char)(0x80 | ((codigo >> 12) & 0x3F));
        bytes[2] = (char)(0x80 | ((codigo >> 6) & 0x3F));
        bytes[3] = (char)(0x80 | (codigo & 0x3F));
    }
    return buffer_adicionar(buffer, bytes, erro);
}

/* Interpreta os escapes do JSON e retorna uma string alocada em UTF-8. */
static char *ler_string(LeitorJSON *leitor)
{
    Buffer texto = {0};
    if (!exigir(leitor, '"')) return NULL;
    while (*leitor->atual && *leitor->atual != '"') {
        unsigned char c = (unsigned char)*leitor->atual++;
        if (c < 0x20) { falhar(leitor, "Controle sem escape em string."); goto erro; }
        if (c == '\\') {
            c = (unsigned char)*leitor->atual;
            if (!c) { falhar(leitor, "String incompleta."); goto erro; }
            ++leitor->atual;
            switch (c) {
            case '"': case '\\': case '/': break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'u': {
                unsigned codigo, baixo;
                if (!hexadecimal4(leitor, &codigo)) goto erro;
                if (codigo >= 0xD800 && codigo <= 0xDBFF) {
                    if (leitor->atual[0] != '\\' || leitor->atual[1] != 'u') {
                        falhar(leitor, "Par substituto Unicode incompleto."); goto erro;
                    }
                    leitor->atual += 2;
                    if (!hexadecimal4(leitor, &baixo)) goto erro;
                    if (baixo < 0xDC00 || baixo > 0xDFFF) {
                        falhar(leitor, "Par substituto Unicode invalido."); goto erro;
                    }
                    codigo = 0x10000 + ((codigo - 0xD800) << 10) + (baixo - 0xDC00);
                } else if (codigo >= 0xDC00 && codigo <= 0xDFFF) {
                    falhar(leitor, "Substituto Unicode isolado."); goto erro;
                }
                if (!adicionar_unicode(&texto, codigo, leitor->erro)) goto erro;
                continue;
            }
            default: falhar(leitor, "Escape de string invalido."); goto erro;
            }
        }
        if (!buffer_caractere(&texto, (char)c, leitor->erro)) goto erro;
    }
    if (!exigir(leitor, '"')) goto erro;
    if (!texto.dados && !buffer_adicionar(&texto, "", leitor->erro)) goto erro;
    return texto.dados;
erro:
    buffer_liberar(&texto);
    return NULL;
}

/* Lê conjuntos do autômato ou sequências de símbolos que preservam repetições. */
static int ler_lista(LeitorJSON *leitor, ListaStrings *lista, int preservar_repeticoes)
{
    if (!exigir(leitor, '[')) return 0;
    if (aceitar(leitor, ']')) return 1;
    do {
        char *item = ler_string(leitor);
        if (!item) return 0;
        if (preservar_repeticoes) {
            char **itens = memoria_vetor(lista->itens, lista->quantidade + 1, sizeof *itens);
            if (!itens) { free(item); return erro_definir(leitor->erro, "Memoria insuficiente."); }
            lista->itens = itens;
            lista->itens[lista->quantidade++] = item;
        } else {
            int ok = lista_adicionar(lista, item, leitor->erro);
            free(item);
            if (!ok) return 0;
        }
        if (aceitar(leitor, ']')) return 1;
        if (!exigir(leitor, ',')) return 0;
    } while (1);
}

/* Lê cada transição na ordem origem, destino e símbolo. */
static int ler_transicoes(LeitorJSON *leitor, Automato *automato)
{
    if (!exigir(leitor, '[')) return 0;
    if (aceitar(leitor, ']')) return 1;
    do {
        char *tripla[3] = {NULL, NULL, NULL};
        int i, ok = exigir(leitor, '[');
        for (i = 0; i < 3 && ok; ++i) {
            if (i && !exigir(leitor, ',')) { ok = 0; break; }
            tripla[i] = ler_string(leitor);
            if (!tripla[i]) ok = 0;
        }
        if (ok) ok = exigir(leitor, ']');
        if (ok) ok = automato_adicionar_transicao(automato, tripla[0], tripla[1], tripla[2], leitor->erro);
        for (i = 0; i < 3; ++i) free(tripla[i]);
        if (!ok) return 0;
        if (aceitar(leitor, ']')) return 1;
        if (!exigir(leitor, ',')) return 0;
    } while (1);
}

/* Identifica as chaves pelo nome e verifica os campos obrigatórios e duplicados. */
static int ler_corpo(LeitorJSON *leitor, Automato *automato)
{
    const char *campos[] = {"alfabeto", "estados", "estados-finais", "estados-iniciais", "transicoes", "descricao"};
    ListaStrings *listas[] = {&automato->alfabeto, &automato->estados, &automato->finais, &automato->iniciais};
    unsigned encontrados = 0;
    if (!exigir(leitor, '{')) return 0;
    if (aceitar(leitor, '}')) return falhar(leitor, "Faltam campos obrigatorios.");
    do {
        char *chave = ler_string(leitor);
        size_t indice;
        int ok;
        if (!chave) return 0;
        for (indice = 0; indice < 6; ++indice) if (!strcmp(chave, campos[indice])) break;
        free(chave);
        if (indice == 6) return falhar(leitor, "Campo nao previsto no padrao.");
        if (encontrados & (1u << indice)) return falhar(leitor, "Campo duplicado.");
        encontrados |= 1u << indice;
        if (!exigir(leitor, ':')) return 0;
        if (indice == 5) {
            /* Metadado da entrada: nao acompanha resultados de transformacoes. */
            char *descricao = ler_string(leitor);
            ok = descricao != NULL;
            free(descricao);
        } else {
            ok = indice == 4 ? ler_transicoes(leitor, automato) : ler_lista(leitor, listas[indice], 0);
        }
        if (!ok) return 0;
        if (aceitar(leitor, '}')) break;
        if (!exigir(leitor, ',')) return 0;
    } while (1);
    return (encontrados & 31u) == 31u ? 1 : falhar(leitor, "Faltam campos obrigatorios.");
}

/* Lê a lista JSON inteira antes de substituir a sequência de saída. */
int ler_sequencia_json(const char *texto, ListaStrings *saida, Erro *erro)
{
    LeitorJSON leitor = {texto, texto, erro};
    ListaStrings sequencia = {0};
    int ok;
    if (!utf8_valido(texto)) return erro_definir(erro, "Sequencia nao esta em UTF-8 valido.");
    if (strncmp(texto, "\xEF\xBB\xBF", 3) == 0) leitor.atual += 3;
    ok = ler_lista(&leitor, &sequencia, 1);
    espacos(&leitor);
    if (ok && *leitor.atual) ok = falhar(&leitor, "Dados depois da sequencia de simbolos.");
    if (ok) {
        lista_liberar(saida);
        *saida = sequencia;
    } else lista_liberar(&sequencia);
    return ok;
}

/* Monta o autômato em uma estrutura temporária e substitui a saída após validar. */
int automato_ler_json(const char *texto, Automato *saida, Erro *erro)
{
    Automato temporario;
    LeitorJSON leitor = {texto, texto, erro};
    char *chave;
    int ok;
    automato_inicializar(&temporario);
    if (!utf8_valido(texto)) return erro_definir(erro, "Arquivo nao esta em UTF-8 valido.");
    if (strncmp(texto, "\xEF\xBB\xBF", 3) == 0) leitor.atual += 3;
    if (!exigir(&leitor, '{')) return 0;
    chave = ler_string(&leitor);
    if (!chave) return 0;
    ok = strcmp(chave, "automato1") == 0;
    free(chave);
    if (!ok) return falhar(&leitor, "A raiz deve conter apenas automato1.");
    ok = exigir(&leitor, ':') && ler_corpo(&leitor, &temporario) && exigir(&leitor, '}');
    espacos(&leitor);
    if (ok && *leitor.atual) ok = falhar(&leitor, "Dados depois do objeto externo.");
    /* A validação após a leitura completa permite referenciar estados e símbolos
       declarados mais adiante no mesmo objeto. */
    if (ok) ok = automato_validar(&temporario, erro);
    if (ok) {
        automato_liberar(saida);
        *saida = temporario;
    } else automato_liberar(&temporario);
    return ok;
}

/* Aplica os escapes de JSON às aspas, barras invertidas e caracteres de controle. */
static int escrever_string(Buffer *buffer, const char *texto, Erro *erro)
{
    const unsigned char *p = (const unsigned char *)texto;
    if (!buffer_caractere(buffer, '"', erro)) return 0;
    for (; *p; ++p) {
        if (*p == '"' || *p == '\\') {
            if (!buffer_caractere(buffer, '\\', erro) || !buffer_caractere(buffer, (char)*p, erro)) return 0;
        } else if (*p < 0x20) {
            char escape[7];
            snprintf(escape, sizeof escape, "\\u%04x", (unsigned)*p);
            if (!buffer_adicionar(buffer, escape, erro)) return 0;
        } else if (!buffer_caractere(buffer, (char)*p, erro)) return 0;
    }
    return buffer_caractere(buffer, '"', erro);
}

/* Serializa uma lista de strings na ordem armazenada. */
static int escrever_lista(Buffer *buffer, const ListaStrings *lista, Erro *erro)
{
    size_t i;
    if (!buffer_caractere(buffer, '[', erro)) return 0;
    for (i = 0; i < lista->quantidade; ++i) {
        if (i && !buffer_adicionar(buffer, ", ", erro)) return 0;
        if (!escrever_string(buffer, lista->itens[i], erro)) return 0;
    }
    return buffer_caractere(buffer, ']', erro);
}

/* Produz o JSON no padrão da entrega. O chamador libera o texto alocado. */
int automato_escrever_json(const Automato *automato, char **texto, Erro *erro)
{
    const char *campos[] = {"alfabeto", "estados", "estados-finais", "estados-iniciais"};
    const ListaStrings *listas[] = {&automato->alfabeto, &automato->estados, &automato->finais, &automato->iniciais};
    Buffer buffer = {0};
    size_t i;
    *texto = NULL;
    if (!automato_validar(automato, erro)) return 0;
    if (!buffer_adicionar(&buffer, "{ \"automato1\" : {\n", erro)) goto falha;
    for (i = 0; i < 4; ++i) {
        if (!buffer_adicionar(&buffer, "  ", erro) || !escrever_string(&buffer, campos[i], erro) ||
            !buffer_adicionar(&buffer, ": ", erro) || !escrever_lista(&buffer, listas[i], erro) ||
            !buffer_adicionar(&buffer, ",\n", erro)) goto falha;
    }
    if (!buffer_adicionar(&buffer, "  \"transicoes\":[\n", erro)) goto falha;
    for (i = 0; i < automato->quantidade_transicoes; ++i) {
        const Transicao *t = &automato->transicoes[i];
        if (!buffer_adicionar(&buffer, "    [", erro) || !escrever_string(&buffer, t->origem, erro) ||
            !buffer_adicionar(&buffer, ", ", erro) || !escrever_string(&buffer, t->destino, erro) ||
            !buffer_adicionar(&buffer, ", ", erro) || !escrever_string(&buffer, t->simbolo, erro) ||
            !buffer_adicionar(&buffer, i + 1 < automato->quantidade_transicoes ? "],\n" : "]\n", erro)) goto falha;
    }
    if (!buffer_adicionar(&buffer, "  ]\n} }\n", erro)) goto falha;
    *texto = buffer.dados;
    return 1;
falha:
    buffer_liberar(&buffer);
    return 0;
}

/* Abre em modo binário e converte o caminho UTF-8 para a API do Windows. */
static FILE *abrir_arquivo(const char *caminho, const char *modo)
{
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, caminho, -1, NULL, 0);
    wchar_t *amplo;
    FILE *arquivo;
    if (!n) return NULL;
    amplo = memoria_vetor(NULL, (size_t)n, sizeof *amplo);
    if (!amplo) return NULL;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, caminho, -1, amplo, n);
    arquivo = _wfopen(amplo, strcmp(modo, "rb") == 0 ? L"rb" : L"wb");
    free(amplo);
    return arquivo;
#else
    return fopen(caminho, modo);
#endif
}

/* Testa se o caminho pode ser aberto para leitura. */
int arquivo_json_existe(const char *caminho)
{
    FILE *arquivo = abrir_arquivo(caminho, "rb");
    if (!arquivo) return 0;
    fclose(arquivo);
    return 1;
}

/* Lê o arquivo em blocos e recusa bytes NUL antes de interpretar o JSON. */
int automato_carregar_json(const char *caminho, Automato *saida, Erro *erro)
{
    FILE *arquivo = abrir_arquivo(caminho, "rb");
    Buffer buffer = {0};
    char bloco[4097];
    size_t lidos;
    int ok = 1;
    if (!arquivo) return erro_definir(erro, "Nao foi possivel abrir: %s", caminho);
    while ((lidos = fread(bloco, 1, sizeof bloco - 1, arquivo)) > 0) {
        if (memchr(bloco, 0, lidos)) { ok = erro_definir(erro, "Byte NUL no arquivo JSON."); break; }
        bloco[lidos] = 0;
        if (!buffer_adicionar(&buffer, bloco, erro)) { ok = 0; break; }
    }
    if (ferror(arquivo)) ok = erro_definir(erro, "Erro ao ler arquivo.");
    fclose(arquivo);
    if (ok) ok = automato_ler_json(buffer.dados ? buffer.dados : "", saida, erro);
    buffer_liberar(&buffer);
    return ok;
}

/* Valida e serializa o autômato antes de gravar o JSON no caminho informado. */
int automato_salvar_json(const Automato *automato, const char *caminho, Erro *erro)
{
    char *texto;
    FILE *arquivo;
    size_t tamanho;
    int ok;
    if (!automato_escrever_json(automato, &texto, erro)) return 0;
    arquivo = abrir_arquivo(caminho, "wb");
    if (!arquivo) { free(texto); return erro_definir(erro, "Nao foi possivel salvar: %s", caminho); }
    tamanho = strlen(texto);
    ok = fwrite(texto, 1, tamanho, arquivo) == tamanho;
    if (fclose(arquivo) != 0) ok = 0;
    free(texto);
    return ok ? 1 : erro_definir(erro, "Erro ao gravar arquivo.");
}
