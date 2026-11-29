#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "gerar_json.h"
#include "../comum/arquivos_json.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Verifica se já existe um autômato para exportar e informa o erro se faltar. */
static int possui_resultado(const Automato *gerado, Erro *erro)
{
    if (!gerado || !gerado->estados.quantidade)
        return erro_definir(erro, "Nenhum automato gerado. Execute primeiro uma operacao de 1 a 4 ou de 6 a 9.");
    return 1;
}

/* Prepara o resultado em JSON para exibição no terminal ou no navegador. */
int gerar_json_automato(const Automato *gerado, char **json, Erro *erro)
{
    *json = NULL;
    if (!possui_resultado(gerado, erro)) return 0;
    return automato_escrever_json(gerado, json, erro);
}

/* Confere o caminho e grava o autômato gerado em disco. */
int salvar_json_gerado(const Automato *gerado, const char *caminho, Erro *erro)
{
    if (!possui_resultado(gerado, erro)) return 0;
    if (!caminho || !*caminho) return erro_definir(erro, "Informe o caminho do arquivo JSON.");
    return automato_salvar_json(gerado, caminho, erro);
}

/* Valida o nome simples e acrescenta .json quando a extensão estiver ausente. */
static int montar_caminho_saida(const char *nome, Buffer *caminho, Erro *erro)
{
    const unsigned char *p = (const unsigned char *)nome;
    size_t n = strlen(nome);
    int tem_extensao;
    if (!n || !utf8_valido(nome) || nome[0] == ' ' || nome[n - 1] == ' ' ||
        nome[n - 1] == '.' || strpbrk(nome, "<>:\"/\\|?*"))
        return erro_definir(erro, "Informe apenas um nome de arquivo valido.");
    for (; *p; ++p)
        if (*p < 0x20 || *p == 0x7f)
            return erro_definir(erro, "O nome do arquivo contem um caractere de controle.");
    tem_extensao = n >= 5 && nome[n - 5] == '.' &&
        tolower((unsigned char)nome[n - 4]) == 'j' && tolower((unsigned char)nome[n - 3]) == 's' &&
        tolower((unsigned char)nome[n - 2]) == 'o' && tolower((unsigned char)nome[n - 1]) == 'n';
    return buffer_adicionar(caminho, "saidas/", erro) && buffer_adicionar(caminho, nome, erro) &&
        (tem_extensao || buffer_adicionar(caminho, ".json", erro));
}

/* Cria a pasta no diretório do projeto e confere se ela é um diretório local. */
static int preparar_pasta_saidas(Erro *erro)
{
#ifdef _WIN32
    DWORD atributos;
    if (CreateDirectoryW(L"saidas", NULL)) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        atributos = GetFileAttributesW(L"saidas");
        if (atributos != INVALID_FILE_ATTRIBUTES && (atributos & FILE_ATTRIBUTE_DIRECTORY) &&
            !(atributos & FILE_ATTRIBUTE_REPARSE_POINT)) return 1;
    }
#else
    struct stat dados;
    if (mkdir("saidas", 0777) == 0) return 1;
    if (errno == EEXIST && lstat("saidas", &dados) == 0 && S_ISDIR(dados.st_mode)) return 1;
#endif
    return erro_definir(erro, "Nao foi possivel usar a pasta saidas/.");
}

/* Grava em um temporário da mesma pasta antes de publicar o arquivo completo. */
static EstadoGravacao gravar_saida(const Automato *gerado, const char *caminho,
                                  int substituir, Erro *erro)
{
    EstadoGravacao estado = SAIDA_ERRO;
#ifdef _WIN32
    wchar_t destino[MAX_PATH], temporario[MAX_PATH];
    char temporario_utf8[MAX_PATH * 4];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, caminho, -1, destino, MAX_PATH)) {
        erro_definir(erro, "Nome de arquivo longo demais.");
        return SAIDA_NOME_INVALIDO;
    }
    if (!GetTempFileNameW(L"saidas", L"lfa", 0, temporario)) {
        erro_definir(erro, "Nao foi possivel preparar a gravacao em saidas/.");
        return SAIDA_ERRO;
    }
    if (!WideCharToMultiByte(CP_UTF8, 0, temporario, -1, temporario_utf8, sizeof temporario_utf8, NULL, NULL))
        erro_definir(erro, "Nao foi possivel ler o caminho temporario.");
    else if (salvar_json_gerado(gerado, temporario_utf8, erro)) {
        if (MoveFileExW(temporario, destino, substituir ? MOVEFILE_REPLACE_EXISTING : 0))
            return SAIDA_GRAVADA;
        DWORD codigo = GetLastError();
        if (!substituir && (codigo == ERROR_ALREADY_EXISTS || codigo == ERROR_FILE_EXISTS))
            estado = SAIDA_EXISTE;
        else
            erro_definir(erro, "Nao foi possivel salvar: %s", caminho);
    }
    DeleteFileW(temporario);
#else
    char temporario[] = "saidas/.lfa-XXXXXX";
    int descritor = mkstemp(temporario);
    if (descritor < 0) {
        erro_definir(erro, "Nao foi possivel preparar a gravacao em saidas/.");
        return SAIDA_ERRO;
    }
    if (close(descritor) != 0)
        erro_definir(erro, "Nao foi possivel fechar o arquivo temporario.");
    else if (salvar_json_gerado(gerado, temporario, erro)) {
        int codigo = substituir ? rename(temporario, caminho) : link(temporario, caminho);
        if (codigo == 0) estado = SAIDA_GRAVADA;
        else if (!substituir && errno == EEXIST) estado = SAIDA_EXISTE;
        else erro_definir(erro, "Nao foi possivel salvar: %s", caminho);
    }
    unlink(temporario);
#endif
    return estado;
}

/* Salva o autômato em saidas/ e informa se o nome escolhido já está ocupado. */
EstadoGravacao salvar_em_saidas(const Automato *gerado, const char *nome,
                              int substituir, Buffer *caminho, Erro *erro)
{
    buffer_liberar(caminho);
    if (!montar_caminho_saida(nome, caminho, erro)) return SAIDA_NOME_INVALIDO;
    if (!preparar_pasta_saidas(erro)) return SAIDA_ERRO;
    return gravar_saida(gerado, caminho->dados, substituir, erro);
}
