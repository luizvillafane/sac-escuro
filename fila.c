/**
 * @file fila.c
 * @brief Implementação da fila dinâmica de clientes (ver fila.h).
 */
#include "fila.h"

#include <stdlib.h>

Fila *criar_fila(void)
{
    Fila *f = (Fila *)malloc(sizeof(Fila));
    if (f == NULL) {
        return NULL;
    }
    f->inicio  = NULL;
    f->fim     = NULL;
    f->tamanho = 0;
    return f;
}

int fila_vazia(const Fila *f)
{
    return f == NULL || f->inicio == NULL;
}

int tamanho_fila(const Fila *f)
{
    return f == NULL ? 0 : f->tamanho;
}

int enfileirar(Fila *f, Cliente c)
{
    Elemento *novo;

    if (f == NULL) {
        return 0;
    }
    novo = (Elemento *)malloc(sizeof(Elemento));
    if (novo == NULL) {
        return 0;
    }
    novo->dados = c;
    novo->prox = NULL;

    if (f->fim == NULL) {
        /* Fila vazia: o novo nó é ao mesmo tempo o início e o fim. */
        f->inicio = novo;
    } else {
        /* Liga o antigo último ao novo nó. */
        f->fim->prox = novo;
    }
    f->fim = novo;
    f->tamanho++;
    return 1;
}

int desenfileirar(Fila *f, Cliente *saida)
{
    Elemento *removido;

    if (fila_vazia(f)) {
        return 0;
    }
    removido = f->inicio;
    if (saida != NULL) {
        *saida = removido->dados;
    }
    f->inicio = removido->prox;
    if (f->inicio == NULL) {
        /* Saiu o único elemento: o fim também deixa de existir. */
        f->fim = NULL;
    }
    free(removido);
    f->tamanho--;
    return 1;
}

int frente_fila(const Fila *f, Cliente *saida)
{
    if (fila_vazia(f) || saida == NULL) {
        return 0;
    }
    *saida = f->inicio->dados;
    return 1;
}

int copiar_fila(const Fila *f, Cliente *vetor, int max)
{
    const Elemento *atual;
    int n = 0;

    if (f == NULL || vetor == NULL) {
        return 0;
    }
    for (atual = f->inicio; atual != NULL && n < max; atual = atual->prox) {
        vetor[n++] = atual->dados;
    }
    return n;
}

void esvaziar_fila(Fila *f)
{
    while (desenfileirar(f, NULL)) {
        /* cada chamada libera um nó */
    }
}

void liberar_fila(Fila *f)
{
    if (f == NULL) {
        return;
    }
    esvaziar_fila(f);
    free(f);
}
