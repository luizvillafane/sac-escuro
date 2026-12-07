/**
 * @file sac.h
 * @brief Central de Atendimento (SAC) da operadora fictícia "Escuro".
 *
 * A central usa filas dinâmicas (fila.h):
 *   - fila prioritária: clientes VIP, idosos e gestantes;
 *   - fila convencional: todos os outros;
 *   - histórico: os últimos clientes chamados, na ordem em que foram chamados
 *     (também é uma fila: quando enche, o registro mais antigo sai primeiro).
 *
 * Regra de escoamento: a cada SAC_REGRA_PRIORITARIOS (2) prioritários
 * atendidos em sequência, 1 convencional é atendido. Se uma das filas estiver
 * vazia, a outra é atendida direto, para ninguém ficar esperando à toa.
 *
 * Estas funções também são exportadas na biblioteca dinâmica (libsac.dll /
 * libsac.so) usada pela interface web em Python, via ctypes.
 */
#ifndef SAC_H
#define SAC_H

#include "fila.h"

/* Exportação de símbolos ao gerar a DLL no Windows. */
#if defined(_WIN32) && defined(SAC_BUILD_DLL)
#define SAC_API __declspec(dllexport)
#else
#define SAC_API
#endif

/** Quantos prioritários são atendidos para cada convencional. */
#define SAC_REGRA_PRIORITARIOS 2

/** Identificadores das filas, usados em sac_listar() e sac_tamanho(). */
#define SAC_FILA_CONVENCIONAL 0
#define SAC_FILA_PRIORITARIA  1
#define SAC_FILA_HISTORICO    2

/** Quantas chamadas o histórico guarda antes de descartar a mais antiga. */
#define SAC_MAX_HISTORICO 50

/** Códigos de retorno das operações. */
#define SAC_OK       1  /**< Operação realizada.                          */
#define SAC_VAZIO    0  /**< Não há ninguém (nas filas ou em atendimento). */
#define SAC_OCUPADO -1  /**< Já existe um cliente em atendimento.          */
#define SAC_ERRO    -2  /**< Parâmetro inválido ou falta de memória.       */

/** @brief Estado da central. */
typedef struct {
    Fila   *prioritaria;             /**< VIP, idosos e gestantes.            */
    Fila   *convencional;            /**< Demais clientes.                    */
    Fila   *historico;               /**< Últimos chamados, em ordem.         */
    int     prioritarios_seguidos;   /**< Prioritários chamados em sequência. */
    int     proximo_protocolo;       /**< Próximo número de protocolo.        */
    int     em_atendimento;          /**< 1 se há cliente no guichê.          */
    Cliente atual;                   /**< Cliente no guichê (se houver).      */
    int     resolvidos_prioritarios; /**< Atendimentos prioritários concluídos.  */
    int     resolvidos_convencionais;/**< Atendimentos convencionais concluídos. */
    int     transferencias;          /**< Total de "transferências de setor".    */
} Sac;

/** @brief Resumo numérico da central, para exibição. */
typedef struct {
    int na_fila_prioritaria;
    int na_fila_convencional;
    int resolvidos_prioritarios;
    int resolvidos_convencionais;
    int transferencias;
    int prioritarios_seguidos;
    int em_atendimento;
} Estatisticas;

/**
 * @brief Cria a central com as filas vazias.
 * @return Ponteiro para a central, ou NULL se faltar memória.
 *         Deve ser liberada com sac_destruir().
 */
SAC_API Sac *sac_criar(void);

/**
 * @brief Libera as filas e a central. Aceita NULL.
 */
SAC_API void sac_destruir(Sac *s);

/**
 * @brief Registra a chegada de um cliente e o coloca no fim da fila certa.
 * @param s      Central.
 * @param nome   Nome do cliente.
 * @param tipo   Um valor de TipoCliente.
 * @param motivo Motivo da ligação.
 * @return O protocolo gerado (> 0), ou SAC_ERRO.
 */
SAC_API int sac_chegada(Sac *s, const char *nome, int tipo, const char *motivo);

/**
 * @brief Chama o próximo cliente para o guichê, respeitando a regra 2 para 1,
 *        e registra a chamada no histórico.
 * @param s     Central.
 * @param saida Onde gravar o cliente chamado (pode ser NULL).
 * @return SAC_OK, SAC_VAZIO (filas vazias) ou SAC_OCUPADO (o guichê ainda
 *         tem cliente: finalize ou transfira antes).
 */
SAC_API int sac_chamar_proximo(Sac *s, Cliente *saida);

/**
 * @brief Mostra quem será o próximo chamado, sem tirar ninguém da fila.
 * @return SAC_OK ou SAC_VAZIO.
 */
SAC_API int sac_espiar_proximo(const Sac *s, Cliente *saida);

/**
 * @brief Copia o cliente que está no guichê.
 * @return SAC_OK ou SAC_VAZIO.
 */
SAC_API int sac_atual(const Sac *s, Cliente *saida);

/**
 * @brief Conclui o atendimento do cliente no guichê.
 * @return SAC_OK ou SAC_VAZIO.
 */
SAC_API int sac_finalizar(Sac *s);

/**
 * @brief "Vou estar transferindo o senhor para o setor responsável": o cliente
 *        do guichê volta para o FIM da própria fila.
 * @return SAC_OK, SAC_VAZIO (ninguém no guichê) ou SAC_ERRO (sem memória).
 */
SAC_API int sac_transferir(Sac *s);

/**
 * @brief Copia os clientes de uma das filas para um vetor, na ordem de saída.
 * @param qual SAC_FILA_PRIORITARIA, SAC_FILA_CONVENCIONAL ou
 *             SAC_FILA_HISTORICO.
 * @return Quantidade copiada.
 */
SAC_API int sac_listar(const Sac *s, int qual, Cliente *vetor, int max);

/**
 * @brief Quantidade de clientes em uma das filas.
 */
SAC_API int sac_tamanho(const Sac *s, int qual);

/**
 * @brief Preenche o resumo numérico da central.
 */
SAC_API void sac_estatisticas(const Sac *s, Estatisticas *e);

/**
 * @brief Nome legível de um TipoCliente ("VIP", "Idoso", ...).
 */
SAC_API const char *sac_nome_tipo(int tipo);

/**
 * @brief Diz se um tipo de cliente vai para a fila prioritária.
 */
SAC_API int sac_tipo_prioritario(int tipo);

#endif /* SAC_H */
