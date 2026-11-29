#include "arquivos_entrada.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#endif

/* Reconhece a extensão .json em maiúsculas ou minúsculas. */
static int extensao_json(const char *nome)
{
    size_t n = strlen(nome), i;
    const char *extensao = ".json";
    if (n < 5) return 0;
    for (i = 0; i < 5; ++i)
        if (tolower((unsigned char)nome[n - 5 + i]) != extensao[i]) return 0;
    return 1;
}

/* Ordena os nomes para que a numeração do menu siga a lista exibida. */
static int comparar_nomes(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

#ifdef _WIN32
/* Usa a API Unicode do Windows e devolve os nomes JSON em UTF-8. */
static int listar_pasta(const char *pasta, ListaStrings *nomes, Erro *erro)
{
    Buffer busca = {0};
    WIN32_FIND_DATAW item;
    HANDLE pesquisa = INVALID_HANDLE_VALUE;
    wchar_t *amplo = NULL;
    int tamanho, ok = 0;
    DWORD codigo;
    if (!buffer_adicionar(&busca, pasta, erro) || !buffer_adicionar(&busca, "/*", erro)) goto fim;
    tamanho = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, busca.dados, -1, NULL, 0);
    if (!tamanho) { erro_definir(erro, "Caminho da pasta nao esta em UTF-8 valido."); goto fim; }
    amplo = memoria_vetor(NULL, (size_t)tamanho, sizeof *amplo);
    if (!amplo) { erro_definir(erro, "Memoria insuficiente."); goto fim; }
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, busca.dados, -1, amplo, tamanho);
    pesquisa = FindFirstFileW(amplo, &item);
    if (pesquisa == INVALID_HANDLE_VALUE) {
        codigo = GetLastError();
        if (codigo == ERROR_FILE_NOT_FOUND) ok = 1;
        else erro_definir(erro, "Nao foi possivel listar a pasta: %s", pasta);
        goto fim;
    }
    do {
        char *nome;
        if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        tamanho = WideCharToMultiByte(CP_UTF8, 0, item.cFileName, -1, NULL, 0, NULL, NULL);
        if (!tamanho) { erro_definir(erro, "Nome de arquivo invalido."); goto fim; }
        nome = malloc((size_t)tamanho);
        if (!nome) { erro_definir(erro, "Memoria insuficiente."); goto fim; }
        WideCharToMultiByte(CP_UTF8, 0, item.cFileName, -1, nome, tamanho, NULL, NULL);
        ok = !extensao_json(nome) || lista_adicionar(nomes, nome, erro);
        free(nome);
        if (!ok) goto fim;
    } while (FindNextFileW(pesquisa, &item));
    if (GetLastError() != ERROR_NO_MORE_FILES) {
        ok = erro_definir(erro, "Erro ao percorrer a pasta: %s", pasta);
    } else ok = 1;
fim:
    if (pesquisa != INVALID_HANDLE_VALUE) FindClose(pesquisa);
    free(amplo);
    buffer_liberar(&busca);
    return ok;
}
#else
/* Percorre a pasta com a API POSIX e seleciona os arquivos JSON regulares. */
static int listar_pasta(const char *pasta, ListaStrings *nomes, Erro *erro)
{
    DIR *diretorio = opendir(pasta);
    struct dirent *item;
    int ok = 0;
    if (!diretorio) return erro_definir(erro, "Nao foi possivel listar a pasta: %s", pasta);
    for (;;) {
        Buffer caminho = {0};
        struct stat dados;
        errno = 0;
        item = readdir(diretorio);
        if (!item) {
            ok = errno == 0;
            if (!ok) erro_definir(erro, "Erro ao percorrer a pasta: %s", pasta);
            break;
        }
        if (!extensao_json(item->d_name)) continue;
        if (!buffer_adicionar(&caminho, pasta, erro) || !buffer_adicionar(&caminho, "/", erro) ||
            !buffer_adicionar(&caminho, item->d_name, erro)) {
            buffer_liberar(&caminho); break;
        }
        if (stat(caminho.dados, &dados) != 0) {
            erro_definir(erro, "Nao foi possivel consultar: %s", caminho.dados);
            buffer_liberar(&caminho); break;
        }
        buffer_liberar(&caminho);
        if (S_ISREG(dados.st_mode) && !lista_adicionar(nomes, item->d_name, erro)) break;
    }
    closedir(diretorio);
    return ok;
}
#endif

/* Monta e ordena o catálogo antes de substituir a lista anterior. */
int entradas_listar(const char *pasta, ListaStrings *nomes, Erro *erro)
{
    ListaStrings encontrados = {0};
    if (!listar_pasta(pasta, &encontrados, erro)) { lista_liberar(&encontrados); return 0; }
    if (encontrados.quantidade > 1)
        qsort(encontrados.itens, encontrados.quantidade, sizeof *encontrados.itens, comparar_nomes);
    lista_liberar(nomes);
    *nomes = encontrados;
    return 1;
}
