/* Auto Translation Core: API C versionada do motor de tradução compartilhado.
 *
 * Regra da API: a tabela de uma versão publicada não muda. Campos, assinaturas e ordem ficam como estão.
 * Função nova vai numa versão nova (TcApi2, TC_GetApi(2)), e a v1 continua como está.
 * Ver docs/DESIGN.md, seção 3.
 *
 * Caminhos e textos em UTF-8. Modelo = pasta de um par (ex.: models/en-pt) com model.bin,
 * vocab.src.spm e vocab.trg.spm (vocab.trg.spm pode ser igual ao vocab.src.spm).
 *
 * Códigos de erro (GetModel, Translate):
 *   0    sucesso
 *   1    argumento inválido, pasta inexistente, caminho não UTF-8, ou handle já solto ou nunca emitido
 *   2    par sem model.bin ou vocab.src.spm, ou falha ao carregar (arquivo corrompido)
 *   3    modelo com falha de tradução e ainda em uso: solte as referências e peça de novo
 *   9    erro interno (exceção capturada); a mensagem vem em err
 *   100+r  erro do motor, r é o código do mcmat (ex.: 105 = exceção dentro do motor, no catch de mcmat_translate);
 *          um inputs[i] NULL em Translate devolve 101
 * Texto de entrada que não é UTF-8 válido: o motor devolve o texto sem mudança, com código 0. O núcleo não valida o texto.
 * O núcleo não lê manifest.json nem confere o vocabulário contra o modelo: um vocabulário trocado pode carregar e traduzir
 * sem erro. Quem chama deve conferir o SHA-256 antes de GetModel. Um model.bin alterado de propósito pode ainda derrubar
 * o processo (limite conhecido: não confere a forma de cada tensor contra o dataLength, o campo type, o alinhamento dos dados nem se o nome termina em NUL).
 * GetModel e ReleaseModel esperam o apiMutex quando precisam carregar ou descarregar um par, e Translate sempre espera.
 * Por isso, carga e descarga de par não devem ser feitas na thread principal do jogo enquanto outra thread traduz.
 * Version devolve 0 e LoadedCount devolve -1 se algo der errado (não há como reportar o erro).
 *
 * Uso: TC_GetApi(1) devolve a tabela. Cada GetModel devolve um handle novo, e cada handle precisa de um
 * ReleaseModel. Handle já solto (ou nunca emitido) é ignorado por ReleaseModel e recusado por Translate
 * com código 1; ele nunca tira a referência de outro dono do mesmo par. Handles nunca se reaproveitam.
 */
#ifndef TRANSLATION_CORE_H
#define TRANSLATION_CORE_H

#ifdef TC_BUILD_DLL
#define TC_API __declspec(dllexport)
#else
#define TC_API __declspec(dllimport)
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define TC_API_VERSION_1 1
#define TC_API_VERSION_2 2

typedef struct TcModel TcModel; /* opaco: handle de uma referência a um par do cache */

typedef struct TcApi1 {
    /* Versão do núcleo e do motor. Escreve em out (truncado sem cortar caractere) e devolve o tamanho total. */
    int (*Version)(char* out, int outlen);

    /* Obtém o par pelo caminho da pasta e devolve um handle novo. Se o par já estiver no cache, o handle
     * aponta para o mesmo modelo. O caminho é resolvido pelo Windows: junção, link e nome curto apontam
     * para o mesmo modelo (caminho local e compartilhamento \\localhost\C$ não). */
    int (*GetModel)(const char* pairDir, TcModel** out, char* err, int errlen);

    /* Solta o handle. Quando o par não tem mais handles e nenhum Translate está em andamento, ele sai do
     * cache se o cache passa do limite (3 pares) ou se o motor falhou. Par com handle ou Translate em andamento
     * nunca sai. O cache só passa de 3 pares quando todos estão em uso. */
    void (*ReleaseModel)(TcModel* m);

    /* Traduz `count` textos independentes. outputs[i] recebe uma string que deve ser liberada com Free.
     * Bloqueante, usa um núcleo de CPU. Em falha, todo outputs[] fica NULL. Devolve 0 em sucesso. */
    int (*Translate)(TcModel* m, const char* const* inputs, int count, char** outputs, char* err, int errlen);

    void (*Free)(char* s);

    /* Quantos pares estão no cache agora, sem contar os que estão carregando (para teste e diagnóstico). */
    int (*LoadedCount)(void);

    /* 1 se o par dessa pasta está no cache agora (sem carregar), 0 se não, ou se o caminho não resolve.
     * Só para teste e diagnóstico. */
    int (*Loaded)(const char* pairDir);
} TcApi1;

/* API v2: a v1 inteira, sem mudança, mais InstallLanguage. Só TC_GetApi(2) devolve esta tabela.
 * Como v1 é o primeiro campo, um ponteiro para TcApi2 também é um ponteiro para TcApi1.
 * Uso: const TcApi2* a = (const TcApi2*)TC_GetApi(2); a->v1.Translate(...); a->InstallLanguage(...). */
typedef struct TcApi2 {
    TcApi1 v1;

    /* Lê o idioma da instalação em <jogo>\Data\SKSE\Plugins\TranslationCore\TranslationCore.ini, seção [General],
     * chave Language. Grava o código canônico (ex.: "PTBR", "RUSSIAN", "CHINESE_TRADITIONAL") em out, sem
     * truncar (out precisa de pelo menos 32 bytes). Não carrega modelo e não traduz nada.
     * Códigos de retorno:
     *   0  sucesso
     *   1  arquivo TranslationCore.ini ausente ou ilegível
     *   2  seção [General] ou chave Language ausente ou vazia
     *   3  código desconhecido (a comparação é exata, em maiúsculas, depois de tirar espaços)
     *   9  erro interno
     * Em erro, out fica vazio e a mensagem vai para err e para TranslationCore.log (na mesma pasta). Quem chama
     * não deve traduzir nada quando o retorno não for 0. */
    int (*InstallLanguage)(char* out, int outlen, char* err, int errlen);
} TcApi2;

/* Devolve a tabela da versão pedida, ou NULL se a versão não existir. Para version 2, o ponteiro é um TcApi2. */
TC_API const TcApi1* TC_GetApi(int version);

#ifdef __cplusplus
}
#endif

#endif /* TRANSLATION_CORE_H */
