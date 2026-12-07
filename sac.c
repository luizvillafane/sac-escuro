/**
 * @file sac.c
 * @brief Implementação da central de atendimento (ver sac.h).
 */
#include "sac.h"

#include <stdlib.h>
#include <string.h>

/** Copia uma string para um campo de tamanho fixo, sempre terminando em '\0'. */
static void copiar_texto(char *destino, const char *origem, size_t tamanho)
{
    if (origem == NULL) {
        origem = "";
    }
    strncpy(destino, origem, tamanho - 1);
    destino[tamanho - 1] = '\0';
}

/** Devolve a fila da central correspondente ao identificador. */
static Fila *fila_de(const Sac *s, int qual)
{
    switch (qual) {
    case SAC_FILA_PRIORITARIA: return s->prioritaria;
    case SAC_FILA_HISTORICO:   return s->historico;
    default:                   return s->convencional;
    }
}

/**
 * Decide de qual fila sai o próximo cliente. É aqui que mora a regra 2 para 1.
 * @return SAC_FILA_PRIORITARIA, SAC_FILA_CONVENCIONAL ou -1 se ambas vazias.
 */
static int escolher_fila(const Sac *s)
{
    int tem_prioritario  = !fila_vazia(s->prioritaria);
    int tem_convencional = !fila_vazia(s->convencional);

    if (!tem_prioritario && !tem_convencional) {
        return -1;
    }
    if (!tem_prioritario) {
        return SAC_FILA_CONVENCIONAL;
    }
    if (!tem_convencional) {
        return SAC_FILA_PRIORITARIA;
    }
    /* As duas têm gente: depois de 2 prioritários seguidos, é a vez de 1
     * convencional. */
    if (s->prioritarios_seguidos >= SAC_REGRA_PRIORITARIOS) {
        return SAC_FILA_CONVENCIONAL;
    }
    return SAC_FILA_PRIORITARIA;
}

Sac *sac_criar(void)
{
    Sac *s = (Sac *)calloc(1, sizeof(Sac));
    if (s == NULL) {
        return NULL;
    }
    s->prioritaria  = criar_fila();
    s->convencional = criar_fila();
    s->historico    = criar_fila();
    if (s->prioritaria == NULL || s->convencional == NULL || s->historico == NULL) {
        sac_destruir(s);
        return NULL;
    }
    s->proximo_protocolo = 1;
    return s;
}

void sac_destruir(Sac *s)
{
    if (s == NULL) {
        return;
    }
    liberar_fila(s->prioritaria);
    liberar_fila(s->convencional);
    liberar_fila(s->historico);
    free(s);
}

int sac_tipo_prioritario(int tipo)
{
    return tipo == VIP || tipo == IDOSO || tipo == GESTANTE;
}

const char *sac_nome_tipo(int tipo)
{
    switch (tipo) {
    case VIP:          return "VIP";
    case IDOSO:        return "Idoso";
    case GESTANTE:     return "Gestante";
    case CONVENCIONAL: return "Convencional";
    default:           return "Desconhecido";
    }
}

int sac_chegada(Sac *s, const char *nome, int tipo, const char *motivo)
{
    Cliente c;
    Fila *destino;

    if (s == NULL || tipo < CONVENCIONAL || tipo > GESTANTE) {
        return SAC_ERRO;
    }
    memset(&c, 0, sizeof(c));
    c.protocolo = s->proximo_protocolo;
    c.tipo      = tipo;
    copiar_texto(c.nome, nome, sizeof(c.nome));
    copiar_texto(c.motivo, motivo, sizeof(c.motivo));

    destino = sac_tipo_prioritario(tipo) ? s->prioritaria : s->convencional;
    if (!enfileirar(destino, c)) {
        return SAC_ERRO;
    }
    s->proximo_protocolo++;
    return c.protocolo;
}

int sac_espiar_proximo(const Sac *s, Cliente *saida)
{
    int qual;

    if (s == NULL || saida == NULL) {
        return SAC_VAZIO;
    }
    qual = escolher_fila(s);
    if (qual < 0) {
        return SAC_VAZIO;
    }
    return frente_fila(fila_de(s, qual), saida) ? SAC_OK : SAC_VAZIO;
}

int sac_chamar_proximo(Sac *s, Cliente *saida)
{
    int qual;

    if (s == NULL) {
        return SAC_ERRO;
    }
    if (s->em_atendimento) {
        return SAC_OCUPADO;
    }
    qual = escolher_fila(s);
    if (qual < 0) {
        return SAC_VAZIO;
    }
    desenfileirar(fila_de(s, qual), &s->atual);
    s->em_atendimento = 1;

    /* Registra a chamada. O histórico tem tamanho limitado: ao passar do
     * limite, a chamada mais antiga é descartada (FIFO de novo). */
    if (enfileirar(s->historico, s->atual) &&
        tamanho_fila(s->historico) > SAC_MAX_HISTORICO) {
        desenfileirar(s->historico, NULL);
    }

    /* Atualiza o contador da regra: prioritário soma, convencional zera. */
    if (qual == SAC_FILA_PRIORITARIA) {
        s->prioritarios_seguidos++;
    } else {
        s->prioritarios_seguidos = 0;
    }
    if (saida != NULL) {
        *saida = s->atual;
    }
    return SAC_OK;
}

int sac_atual(const Sac *s, Cliente *saida)
{
    if (s == NULL || saida == NULL || !s->em_atendimento) {
        return SAC_VAZIO;
    }
    *saida = s->atual;
    return SAC_OK;
}

int sac_finalizar(Sac *s)
{
    if (s == NULL || !s->em_atendimento) {
        return SAC_VAZIO;
    }
    if (sac_tipo_prioritario(s->atual.tipo)) {
        s->resolvidos_prioritarios++;
    } else {
        s->resolvidos_convencionais++;
    }
    s->em_atendimento = 0;
    return SAC_OK;
}

int sac_transferir(Sac *s)
{
    Cliente c;
    Fila *destino;

    if (s == NULL || !s->em_atendimento) {
        return SAC_VAZIO;
    }
    c = s->atual;
    c.transferencias++;
    destino = sac_tipo_prioritario(c.tipo) ? s->prioritaria : s->convencional;
    if (!enfileirar(destino, c)) {
        return SAC_ERRO;
    }
    s->transferencias++;
    s->em_atendimento = 0;
    return SAC_OK;
}

int sac_listar(const Sac *s, int qual, Cliente *vetor, int max)
{
    if (s == NULL) {
        return 0;
    }
    return copiar_fila(fila_de(s, qual), vetor, max);
}

int sac_tamanho(const Sac *s, int qual)
{
    if (s == NULL) {
        return 0;
    }
    return tamanho_fila(fila_de(s, qual));
}

void sac_estatisticas(const Sac *s, Estatisticas *e)
{
    if (s == NULL || e == NULL) {
        return;
    }
    e->na_fila_prioritaria      = tamanho_fila(s->prioritaria);
    e->na_fila_convencional     = tamanho_fila(s->convencional);
    e->resolvidos_prioritarios  = s->resolvidos_prioritarios;
    e->resolvidos_convencionais = s->resolvidos_convencionais;
    e->transferencias           = s->transferencias;
    e->prioritarios_seguidos    = s->prioritarios_seguidos;
    e->em_atendimento           = s->em_atendimento;
}
