/**
 * @file fila.h
 * @brief Fila dinâmica (FIFO) de clientes, implementada como lista encadeada.
 *
 * O primeiro cliente a entrar é o primeiro a sair. Cada elemento é alocado
 * com malloc; a fila guarda um ponteiro para o início (de onde se remove) e
 * outro para o fim (onde se insere), então inserir e remover custam O(1).
 *
 *   inicio                                        fim
 *     |                                            |
 *     v                                            v
 *   [Elemento] -> [Elemento] -> [Elemento] -> [Elemento] -> NULL
 *    (sai)                                      (entra)
 */
#ifndef FILA_H
#define FILA_H

#define TAM_NOME   64 /**< Tamanho máximo do nome (com o '\0'). */
#define TAM_MOTIVO 96 /**< Tamanho máximo do motivo da ligação (com o '\0'). */

/**
 * @brief Categoria do cliente. Tudo que não é CONVENCIONAL vai para a fila
 *        prioritária.
 */
typedef enum {
    CONVENCIONAL = 0,
    VIP          = 1,
    IDOSO        = 2,
    GESTANTE     = 3
} TipoCliente;

/** @brief Dado guardado na fila: um cliente aguardando atendimento. */
typedef struct Cliente {
    int  protocolo;          /**< Número sequencial gerado na chegada.         */
    int  tipo;               /**< Um valor de TipoCliente.                     */
    int  transferencias;     /**< Quantas vezes já foi "transferido de setor". */
    char nome[TAM_NOME];     /**< Nome do cliente.                             */
    char motivo[TAM_MOTIVO]; /**< Motivo da ligação.                           */
} Cliente;

/** @brief Elemento da lista encadeada: um cliente e o ponteiro para o próximo. */
typedef struct Elemento {
    Cliente          dados;
    struct Elemento *prox;
} Elemento;

/** @brief A fila: ponteiros para as duas pontas e a quantidade de elementos. */
typedef struct Fila {
    Elemento *inicio;  /**< Próximo a sair (NULL se a fila está vazia).   */
    Elemento *fim;     /**< Último que entrou (NULL se a fila está vazia). */
    int       tamanho; /**< Quantidade de clientes na fila.               */
} Fila;

/**
 * @brief Cria uma fila vazia.
 * @return Ponteiro para a fila, ou NULL se faltar memória.
 *         Deve ser liberada com liberar_fila().
 */
Fila *criar_fila(void);

/**
 * @brief Libera todos os elementos e a própria fila. Aceita NULL.
 */
void liberar_fila(Fila *f);

/**
 * @brief Insere um cliente no fim da fila (enqueue).
 * @param f Fila de destino.
 * @param c Cliente a inserir (é copiado para dentro do elemento).
 * @return 1 se inseriu, 0 se faltou memória ou f é NULL.
 */
int enfileirar(Fila *f, Cliente c);

/**
 * @brief Remove o cliente do início da fila (dequeue).
 * @param f     Fila de origem.
 * @param saida Onde gravar o cliente removido (pode ser NULL para descartar).
 * @return 1 se removeu, 0 se a fila estava vazia.
 */
int desenfileirar(Fila *f, Cliente *saida);

/**
 * @brief Consulta o cliente do início da fila sem removê-lo (front).
 * @param f     Fila consultada.
 * @param saida Onde gravar a cópia do cliente.
 * @return 1 se havia cliente, 0 se a fila estava vazia.
 */
int frente_fila(const Fila *f, Cliente *saida);

/**
 * @brief Diz se a fila está vazia.
 * @return 1 se vazia (ou se f for NULL), 0 caso contrário.
 */
int fila_vazia(const Fila *f);

/**
 * @brief Quantidade de clientes na fila.
 */
int tamanho_fila(const Fila *f);

/**
 * @brief Copia os clientes da fila para um vetor, do início para o fim,
 *        sem alterar a fila. Serve para exibir a fila na tela.
 * @param f     Fila consultada.
 * @param vetor Vetor de destino.
 * @param max   Capacidade do vetor.
 * @return Quantidade de clientes copiados.
 */
int copiar_fila(const Fila *f, Cliente *vetor, int max);

/**
 * @brief Remove todos os clientes, liberando os elementos. A fila continua
 *        válida (vazia).
 */
void esvaziar_fila(Fila *f);

#endif /* FILA_H */
