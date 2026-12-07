/**
 * @file main.c
 * @brief Demonstração em terminal da Central de Atendimento "Escuro".
 *
 * Paródia de SAC de operadora: o atendente (você) recebe ligações, chama o
 * próximo da fila, transfere o cliente "para o setor responsável" e, de vez em
 * quando, até resolve o problema.
 *
 * A tela é redesenhada a cada ação e sempre mostra o painel da central: quem
 * está no guichê, as duas filas, em que ponto da regra 2 para 1 estamos e a
 * ordem em que os clientes foram chamados.
 *
 * Com a simulação do dia ligada (opção 8), a central tem expediente das 8h às
 * 18h: cada ação de atendimento gasta alguns minutos e, enquanto o relógio
 * anda, novas ligações entram sozinhas nas filas.
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L /* isatty() e fileno() */
#endif

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#endif

#include "sac.h"

#define MAX_LISTAGEM    256
#define LINHAS_POR_FILA 6    /* clientes exibidos por fila no painel */
#define TAM_AVISO       4096
#define LIMITE_ESPERA   12   /* com tanta gente esperando, ninguém mais consegue ligar */
#define CLIENTES_NO_INICIO 3 /* ligações já na espera quando o dia começa */

/* Simulação do dia: o expediente, em minutos desde a meia-noite, e quanto
 * tempo cada ação de atendimento gasta. */
#define DIA_INICIO         (8 * 60)
#define DIA_FIM            (18 * 60)
#define MINUTOS_CHAMAR     5
#define MINUTOS_RESOLVER   20
#define MINUTOS_TRANSFERIR 5
#define LARGURA_BARRA      20 /* tamanho da barra de progresso do dia */

/* ------------------------------------------------------------------ */
/* Terminal: cores, limpeza de tela e avisos                           */
/* ------------------------------------------------------------------ */

/** 1 quando a saída é um terminal de verdade (e não um arquivo ou pipe). */
static int terminal_interativo = 0;

#define VERMELHO "\x1b[1;31m"
#define AMARELO  "\x1b[33m"
#define AZUL     "\x1b[36m"
#define VERDE    "\x1b[32m"
#define NEGRITO  "\x1b[1m"
#define FRACO    "\x1b[2m"
#define NORMAL   "\x1b[0m"

/** Devolve o código de cor, ou "" quando a saída não é um terminal. */
static const char *cor(const char *codigo)
{
    return terminal_interativo ? codigo : "";
}

static const char *cor_do_tipo(int tipo)
{
    return cor(sac_tipo_prioritario(tipo) ? AMARELO : AZUL);
}

static void preparar_terminal(void)
{
#ifdef _WIN32
    HANDLE saida = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD modo;

    /* Acentos (os fontes são UTF-8) e códigos de cor no console do Windows. */
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    terminal_interativo = _isatty(_fileno(stdout));
    if (terminal_interativo && GetConsoleMode(saida, &modo)) {
        SetConsoleMode(saida, modo | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#else
    terminal_interativo = isatty(fileno(stdout));
#endif
}

static void limpar_tela(void)
{
    if (terminal_interativo) {
        printf("\x1b[2J\x1b[H");
    } else {
        printf("\n");
    }
}

/**
 * Texto com o resultado da última ação. As ações escrevem aqui (em vez de
 * imprimir direto) porque a tela é limpa e redesenhada logo em seguida; o
 * aviso aparece logo abaixo do painel.
 */
static char aviso[TAM_AVISO] = "";

static void avisar(const char *formato, ...)
{
    size_t usado = strlen(aviso);
    va_list args;

    if (usado >= sizeof(aviso) - 1) {
        return;
    }
    va_start(args, formato);
    vsnprintf(aviso + usado, sizeof(aviso) - usado, formato, args);
    va_end(args);
}

/* ------------------------------------------------------------------ */
/* Entrada de dados                                                    */
/* ------------------------------------------------------------------ */

/** Lê uma linha do teclado, sem o '\n'. Devolve 0 se a entrada acabou. */
static int ler_linha(const char *pergunta, char *destino, int tamanho)
{
    size_t n;

    printf("%s", pergunta);
    fflush(stdout);
    if (fgets(destino, tamanho, stdin) == NULL) {
        destino[0] = '\0';
        return 0;
    }
    n = strlen(destino);
    if (n > 0 && destino[n - 1] == '\n') {
        destino[n - 1] = '\0';
    } else {
        /* A linha não coube: descarta o resto. */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    return 1;
}

/** Lê um número inteiro. Devolve -1 se o texto não for número e 0 (sair) se
 *  a entrada acabou. */
static int ler_inteiro(const char *pergunta)
{
    char texto[32];
    char *fim;
    long valor;

    if (!ler_linha(pergunta, texto, sizeof(texto))) {
        return 0;
    }
    valor = strtol(texto, &fim, 10);
    if (fim == texto) {
        return -1;
    }
    return (int)valor;
}

/* ------------------------------------------------------------------ */
/* Textos da paródia                                                   */
/* ------------------------------------------------------------------ */

static const char *FRASES_DE_ESPERA[] = {
    "Sua ligação é muito importante para nós. Por isso ela vai demorar.",
    "Todos os nossos atendentes estão ocupados fingindo que o sistema caiu.",
    "Para continuar esperando, continue esperando.",
    "Você sabia? Pelo aplicativo Meu Escuro também não funciona.",
    "Anote o protocolo. Ele não serve para nada, mas anote.",
    "Tempo estimado de espera: sim."
};

/** Quem costuma ligar: cada pessoa tem sempre a mesma categoria. */
static const struct {
    const char *nome;
    int tipo;
} PESSOAS[] = {
    {"Dona Marlene", IDOSO},     {"Seu Agenor", IDOSO},       {"Dona Cida", IDOSO},
    {"Seu Valdir", IDOSO},       {"Dona Neusa", IDOSO},       {"Seu Osvaldo", IDOSO},
    {"Dr. Otávio", VIP},         {"Dra. Helena", VIP},        {"Comendador Braga", VIP},
    {"Priscila", GESTANTE},      {"Thaynara", GESTANTE},      {"Bianca", GESTANTE},
    {"Kleber", CONVENCIONAL},    {"Jéssica", CONVENCIONAL},   {"Wesley", CONVENCIONAL},
    {"Rosângela", CONVENCIONAL}, {"Maicon", CONVENCIONAL},    {"Suelen", CONVENCIONAL},
    {"Cleiton", CONVENCIONAL},   {"Tatiane", CONVENCIONAL},   {"Jonas", CONVENCIONAL},
    {"Érica", CONVENCIONAL},     {"Rogério", CONVENCIONAL},   {"Luana", CONVENCIONAL}
};

static const char *MOTIVOS[] = {
    "internet caiu de novo", "cobrança de serviço que não pediu",
    "quer falar com o gerente", "quer cancelar o plano",
    "sinal some dentro de casa", "o técnico não apareceu",
    "fatura veio em dobro", "controle remoto parou",
    "pagou e cortaram mesmo assim", "está há 40 minutos na musiquinha"
};

#define TOTAL(vetor) ((int)(sizeof(vetor) / sizeof((vetor)[0])))

/** Devolve uma frase de espera diferente a cada chamada. */
static const char *frase_de_espera(void)
{
    static int proxima = 0;
    const char *frase = FRASES_DE_ESPERA[proxima];
    proxima = (proxima + 1) % TOTAL(FRASES_DE_ESPERA);
    return frase;
}

/* ------------------------------------------------------------------ */
/* Simulação do dia                                                    */
/* ------------------------------------------------------------------ */

/*
 * Com a simulação ligada, o relógio vai das 8h às 18h. Ele anda a cada ação
 * de atendimento (o programa fica parado esperando a opção, então o tempo não
 * corre sozinho) e, enquanto anda, clientes ligam. O movimento depende da
 * fase do dia e do tipo de dia.
 */

/** 1 quando a simulação do dia está ligada (opção 8). */
static int simulacao_do_dia = 1;

/** Fases do dia. `ate`: minuto em que a fase termina; `intervalo`: tempo
 *  médio, em minutos, entre uma ligação e outra. */
static const struct {
    int ate;
    const char *nome;
    int intervalo;
} FASES[] = {
    {9 * 60 + 30,  "Abertura: todo mundo acordou sem internet", 30},
    {11 * 60 + 30, "Manhã tranquila", 60},
    {13 * 60 + 30, "Almoço: metade da central sumiu", 40},
    {15 * 60,      "Tarde morna", 60},
    {16 * 60,      "Caiu o sinal no bairro inteiro", 10},
    {17 * 60 + 30, "Vencimento da fatura", 45},
    {DIA_FIM,      "Último minuto: \"ainda dá tempo?\"", 15}
};

/** O tipo de dia estica ou encolhe o intervalo entre as ligações. */
static const struct {
    const char *nome;
    double fator;
} TIPOS_DE_DIA[] = {
    {"Dia calmo", 1.6}, {"Dia normal", 1.0}, {"Segunda-feira", 0.55}
};

static int minuto_do_dia = DIA_INICIO; /* hora simulada, em minutos */
static int tipo_de_dia = 1;            /* índice em TIPOS_DE_DIA */
static int resolvidos_no_inicio = 0;   /* para contar só os resolvidos de hoje */

static int dia_encerrado(void)
{
    return minuto_do_dia >= DIA_FIM;
}

/** Índice, em FASES, da fase em que o relógio está. */
static int fase_atual(void)
{
    int i = 0;

    while (i < TOTAL(FASES) - 1 && minuto_do_dia >= FASES[i].ate) {
        i++;
    }
    return i;
}

/* ------------------------------------------------------------------ */
/* Painel da central                                                   */
/* ------------------------------------------------------------------ */

static void linha(void)
{
    printf("%s------------------------------------------------------------------------%s\n",
           cor(FRACO), cor(NORMAL));
}

/** Imprime "Nome (Tipo) - motivo [transferido Nx]" na cor da categoria. */
static void imprimir_cliente(const Cliente *c)
{
    printf("%s%s%s (%s)", cor_do_tipo(c->tipo), c->nome, cor(NORMAL), sac_nome_tipo(c->tipo));
    if (c->motivo[0] != '\0') {
        printf(" - %s", c->motivo);
    }
    if (c->transferencias > 0) {
        printf(" %s[transferido %dx]%s", cor(FRACO), c->transferencias, cor(NORMAL));
    }
}

/** Lista uma fila; a seta "=>" marca quem será o próximo chamado. */
static void imprimir_fila(const Sac *sac, int qual, const char *titulo, int protocolo_proximo)
{
    Cliente lista[MAX_LISTAGEM];
    int total = sac_tamanho(sac, qual);
    int n = sac_listar(sac, qual, lista, MAX_LISTAGEM);
    int i;

    printf(" %s%s%s  %d aguardando\n", cor(NEGRITO), titulo, cor(NORMAL), total);
    if (n == 0) {
        printf("      %s(vazia)%s\n", cor(FRACO), cor(NORMAL));
    }
    for (i = 0; i < n && i < LINHAS_POR_FILA; i++) {
        printf("  %s %d. ", lista[i].protocolo == protocolo_proximo ? "=>" : "  ", i + 1);
        imprimir_cliente(&lista[i]);
        printf("\n");
    }
    if (total > LINHAS_POR_FILA) {
        printf("      %s... e mais %d%s\n", cor(FRACO), total - LINHAS_POR_FILA, cor(NORMAL));
    }
}

/** Mostra em que ponto do ciclo "2 prioritários, 1 convencional" estamos. */
static void imprimir_regra(const Sac *sac, const Cliente *proximo, int tem_proximo)
{
    Estatisticas e;
    int feitos;
    int i;

    sac_estatisticas(sac, &e);
    feitos = e.prioritarios_seguidos;
    if (feitos > SAC_REGRA_PRIORITARIOS) {
        feitos = SAC_REGRA_PRIORITARIOS;
    }

    printf(" %sREGRA %d PARA 1%s   ", cor(NEGRITO), SAC_REGRA_PRIORITARIOS, cor(NORMAL));
    for (i = 0; i < SAC_REGRA_PRIORITARIOS; i++) {
        printf("%s[%c] prioritário%s  ", cor(AMARELO), i < feitos ? 'x' : ' ', cor(NORMAL));
    }
    printf("%s[ ] convencional%s\n", cor(AZUL), cor(NORMAL));

    printf("                   ");
    if (!tem_proximo) {
        printf("%sfilas vazias%s\n", cor(FRACO), cor(NORMAL));
    } else if (sac_tipo_prioritario(proximo->tipo)) {
        printf("vez de um %sPRIORITÁRIO%s%s\n", cor(AMARELO), cor(NORMAL),
               feitos >= SAC_REGRA_PRIORITARIOS ? " (fila convencional vazia)" : "");
    } else {
        printf("vez de um %sCONVENCIONAL%s%s\n", cor(AZUL), cor(NORMAL),
               feitos < SAC_REGRA_PRIORITARIOS ? " (fila prioritária vazia)" : "");
    }
}

/** Ordem em que os clientes foram chamados: P = prioritário, C = convencional. */
static void imprimir_historico(const Sac *sac)
{
    Cliente lista[MAX_LISTAGEM];
    int n = sac_listar(sac, SAC_FILA_HISTORICO, lista, MAX_LISTAGEM);
    int i;

    printf(" %sORDEM DE CHAMADA%s  ", cor(NEGRITO), cor(NORMAL));
    if (n == 0) {
        printf("%s(ninguém foi chamado ainda)%s", cor(FRACO), cor(NORMAL));
    }
    for (i = 0; i < n; i++) {
        printf("%s%c%s ", cor_do_tipo(lista[i].tipo),
               sac_tipo_prioritario(lista[i].tipo) ? 'P' : 'C', cor(NORMAL));
    }
    printf("\n");
}

static void imprimir_numeros(const Sac *sac)
{
    Estatisticas e;

    sac_estatisticas(sac, &e);
    printf(" %sRESOLVIDOS%s        prioritários: %d   convencionais: %d     %sTRANSFERÊNCIAS%s  %d\n",
           cor(NEGRITO), cor(NORMAL), e.resolvidos_prioritarios, e.resolvidos_convencionais,
           cor(NEGRITO), cor(NORMAL), e.transferencias);
}

/** Relógio do dia: hora, barra de progresso do expediente, tipo de dia e fase. */
static void imprimir_relogio(void)
{
    int cheios = (minuto_do_dia - DIA_INICIO) * LARGURA_BARRA / (DIA_FIM - DIA_INICIO);
    int i;

    printf(" %s%02d:%02d%s  [%s", cor(NEGRITO), minuto_do_dia / 60, minuto_do_dia % 60,
           cor(NORMAL), cor(VERMELHO));
    for (i = 0; i < LARGURA_BARRA; i++) {
        if (i == cheios) {
            printf("%s%s", cor(NORMAL), cor(FRACO));
        }
        putchar(i < cheios ? '#' : '-');
    }
    printf("%s]  %s%s%s - %s\n", cor(NORMAL), cor(NEGRITO), TIPOS_DE_DIA[tipo_de_dia].nome,
           cor(NORMAL), dia_encerrado() ? "Expediente encerrado" : FASES[fase_atual()].nome);
}

static void imprimir_painel(const Sac *sac)
{
    Cliente atual;
    Cliente proximo;
    int tem_proximo = sac_espiar_proximo(sac, &proximo) == SAC_OK;
    int protocolo_proximo = tem_proximo ? proximo.protocolo : -1;

    printf("%s ESCURO%s - Central de Atendimento      %s\"A operadora que te deixa no escuro.\"%s\n",
           cor(VERMELHO), cor(NORMAL), cor(FRACO), cor(NORMAL));
    if (simulacao_do_dia) {
        imprimir_relogio();
    }
    linha();

    printf(" %sGUICHÊ%s   ", cor(NEGRITO), cor(NORMAL));
    if (sac_atual(sac, &atual) == SAC_OK) {
        imprimir_cliente(&atual);
        printf("\n          %sprotocolo 2026%08d%s\n", cor(FRACO), atual.protocolo, cor(NORMAL));
    } else {
        printf("%slivre%s\n", cor(VERDE), cor(NORMAL));
    }
    printf("\n");

    imprimir_fila(sac, SAC_FILA_PRIORITARIA, "FILA PRIORITÁRIA ", protocolo_proximo);
    imprimir_fila(sac, SAC_FILA_CONVENCIONAL, "FILA CONVENCIONAL", protocolo_proximo);
    printf("\n");

    imprimir_regra(sac, &proximo, tem_proximo);
    imprimir_historico(sac);
    imprimir_numeros(sac);
    linha();
}

static void imprimir_menu(const Sac *sac)
{
    Cliente c;
    int ocupado = sac_atual(sac, &c) == SAC_OK;
    int tem_fila = sac_espiar_proximo(sac, &c) == SAC_OK;
    /* Opções que não servem agora aparecem apagadas. */
    const char *chamar   = cor(!ocupado && tem_fila ? NORMAL : FRACO);
    const char *no_guich = cor(ocupado ? NORMAL : FRACO);
    const char *todos    = cor(ocupado || tem_fila ? NORMAL : FRACO);

    printf(" %sChegada%s      1. Nova ligação         2. Ligação aleatória    3. Carregar 8 de exemplo\n",
           cor(NEGRITO), cor(NORMAL));
    printf(" %sAtendimento%s  %s4. Chamar próximo%s       %s5. Resolver problema    6. Transferir de setor%s\n",
           cor(NEGRITO), cor(NORMAL), chamar, cor(NORMAL), no_guich, cor(NORMAL));
    printf(" %sCentral%s      %s7. Atender todos%s        8. Simulação do dia: %s%s%s\n",
           cor(NEGRITO), cor(NORMAL), todos, cor(NORMAL),
           cor(simulacao_do_dia ? VERDE : FRACO), simulacao_do_dia ? "LIGADA" : "DESLIGADA",
           cor(NORMAL));
    printf("              9. Reiniciar            0. Sair");
    if (simulacao_do_dia && dia_encerrado()) {
        /* Só aparece depois das 18h. */
        printf("                 %s10. Começar outro dia%s", cor(VERDE), cor(NORMAL));
    }
    printf("\n");
}

/* ------------------------------------------------------------------ */
/* Ações do menu                                                       */
/* ------------------------------------------------------------------ */

/** Registra a chegada e avisa em qual fila o cliente entrou. */
static void registrar_chegada(Sac *sac, const char *nome, int tipo, const char *motivo)
{
    int protocolo = sac_chegada(sac, nome, tipo, motivo);

    if (protocolo == SAC_ERRO) {
        avisar("Erro: não foi possível registrar a ligação.\n");
        return;
    }
    avisar("%s (%s) entrou no fim da fila %s. Protocolo 2026%08d.\n", nome, sac_nome_tipo(tipo),
           sac_tipo_prioritario(tipo) ? "PRIORITÁRIA" : "CONVENCIONAL", protocolo);
}

static void acao_nova_ligacao(Sac *sac)
{
    char nome[TAM_NOME];
    char motivo[TAM_MOTIVO];
    int tipo;

    printf("\n");
    ler_linha(" Nome do cliente: ", nome, sizeof(nome));
    if (nome[0] == '\0') {
        avisar("Nome vazio, ligação descartada (como sempre).\n");
        return;
    }
    printf(" Tipo:  0 Convencional   1 VIP   2 Idoso   3 Gestante\n");
    tipo = ler_inteiro(" Escolha: ");
    if (tipo < CONVENCIONAL || tipo > GESTANTE) {
        avisar("Tipo inválido.\n");
        return;
    }
    ler_linha(" Motivo da ligação: ", motivo, sizeof(motivo));

    registrar_chegada(sac, nome, tipo, motivo);
    avisar("~ %s ~\n", frase_de_espera());
}

/** Diz se já existe alguém com esse nome no guichê ou esperando. */
static int ja_esta_na_central(const Sac *sac, const char *nome)
{
    Cliente lista[MAX_LISTAGEM];
    Cliente atual;
    int qual, n, i;

    if (sac_atual(sac, &atual) == SAC_OK && strcmp(atual.nome, nome) == 0) {
        return 1;
    }
    for (qual = SAC_FILA_CONVENCIONAL; qual <= SAC_FILA_PRIORITARIA; qual++) {
        n = sac_listar(sac, qual, lista, MAX_LISTAGEM);
        for (i = 0; i < n; i++) {
            if (strcmp(lista[i].nome, nome) == 0) {
                return 1;
            }
        }
    }
    return 0;
}

/** Sorteia alguém da lista, de preferência quem ainda não está na central. */
static int sortear_pessoa(const Sac *sac)
{
    int tentativa;
    int quem = rand() % TOTAL(PESSOAS);

    for (tentativa = 0; tentativa < 30 && ja_esta_na_central(sac, PESSOAS[quem].nome); tentativa++) {
        quem = rand() % TOTAL(PESSOAS);
    }
    return quem;
}

static int total_esperando(const Sac *sac)
{
    return sac_tamanho(sac, SAC_FILA_PRIORITARIA) + sac_tamanho(sac, SAC_FILA_CONVENCIONAL);
}

static void acao_ligacao_aleatoria(Sac *sac)
{
    int quem = sortear_pessoa(sac);

    registrar_chegada(sac, PESSOAS[quem].nome, PESSOAS[quem].tipo, MOTIVOS[rand() % TOTAL(MOTIVOS)]);
}

/**
 * Faz o relógio andar `minutos` (ou até o fim do expediente). A cada minuto
 * simulado pode entrar uma ligação: a chance é de 1 em `intervalo` da fase,
 * ajustado pelo tipo de dia. Com `detalhar`, cada chegada e cada troca de
 * fase é avisada na tela.
 *
 * @return Quantas ligações entraram nesse tempo.
 */
static int passar_tempo(Sac *sac, int minutos, int detalhar)
{
    int chegaram = 0;
    int lotou = 0;
    int i, fase, quem;
    double chance;

    if (!simulacao_do_dia) {
        return 0;
    }
    for (i = 0; i < minutos && !dia_encerrado(); i++) {
        fase = fase_atual();
        minuto_do_dia++;
        if (dia_encerrado()) {
            break;
        }
        if (fase_atual() != fase) {
            fase = fase_atual();
            if (detalhar) {
                avisar("  %02d:%02d  %s\n", minuto_do_dia / 60, minuto_do_dia % 60, FASES[fase].nome);
            }
        }

        chance = 1.0 / (FASES[fase].intervalo * TIPOS_DE_DIA[tipo_de_dia].fator);
        if (rand() >= chance * RAND_MAX) {
            continue; /* ninguém ligou neste minuto */
        }
        if (total_esperando(sac) >= LIMITE_ESPERA) {
            lotou = 1;
            continue;
        }
        quem = sortear_pessoa(sac);
        if (sac_chegada(sac, PESSOAS[quem].nome, PESSOAS[quem].tipo,
                        MOTIVOS[rand() % TOTAL(MOTIVOS)]) == SAC_ERRO) {
            continue;
        }
        chegaram++;
        if (detalhar) {
            avisar("  %02d:%02d  + Nova ligação: %s (%s) entrou na fila %s.\n", minuto_do_dia / 60,
                   minuto_do_dia % 60, PESSOAS[quem].nome, sac_nome_tipo(PESSOAS[quem].tipo),
                   sac_tipo_prioritario(PESSOAS[quem].tipo) ? "prioritária" : "convencional");
        }
    }
    if (lotou && detalhar) {
        avisar("  Linhas ocupadas: %d na espera, ninguém mais consegue ligar.\n", LIMITE_ESPERA);
    }
    return chegaram;
}

/**
 * Põe o relógio nas 8h. Com a simulação ligada, o dia já abre com gente na
 * linha: quem ficou de ontem continua esperando e, se forem poucos, chegam
 * mais alguns até completar CLIENTES_NO_INICIO.
 */
static void comecar_dia(Sac *sac)
{
    Estatisticas e;
    int quem;

    minuto_do_dia = DIA_INICIO;
    sac_estatisticas(sac, &e);
    resolvidos_no_inicio = e.resolvidos_prioritarios + e.resolvidos_convencionais;
    if (!simulacao_do_dia) {
        return;
    }
    while (total_esperando(sac) < CLIENTES_NO_INICIO) {
        quem = sortear_pessoa(sac);
        if (sac_chegada(sac, PESSOAS[quem].nome, PESSOAS[quem].tipo,
                        MOTIVOS[rand() % TOTAL(MOTIVOS)]) == SAC_ERRO) {
            break;
        }
    }
    avisar("%s: o expediente abriu com %d ligações na espera.\n", TIPOS_DE_DIA[tipo_de_dia].nome,
           total_esperando(sac));
}

/** Pergunta como vai ser o dia. Qualquer resposta fora da lista mantém o atual. */
static void escolher_tipo_de_dia(void)
{
    char pergunta[64];
    int i, escolha;

    printf("\n Como vai ser o dia? ");
    for (i = 0; i < TOTAL(TIPOS_DE_DIA); i++) {
        printf("  %d %s", i + 1, TIPOS_DE_DIA[i].nome);
    }
    printf("\n");
    snprintf(pergunta, sizeof(pergunta), " Escolha (Enter = %s): ", TIPOS_DE_DIA[tipo_de_dia].nome);
    escolha = ler_inteiro(pergunta);
    if (escolha >= 1 && escolha <= TOTAL(TIPOS_DE_DIA)) {
        tipo_de_dia = escolha - 1;
    }
}

/** Resumo das 18h: o que foi resolvido hoje e quem ficou para amanhã. */
static void avisar_encerramento(const Sac *sac)
{
    Estatisticas e;

    sac_estatisticas(sac, &e);
    avisar("  18:00  Expediente encerrado. \"Nosso horário de atendimento é das 8h às 18h.\"\n");
    avisar("         Resolvidos hoje: %d. Ficaram para amanhã: %d.\n",
           e.resolvidos_prioritarios + e.resolvidos_convencionais - resolvidos_no_inicio,
           total_esperando(sac));
}

static void acao_carregar_exemplo(Sac *sac)
{
    sac_chegada(sac, "Dona Marlene", IDOSO, "internet caiu de novo");
    sac_chegada(sac, "Kleber", CONVENCIONAL, "cobrança de serviço que não pediu");
    sac_chegada(sac, "Dr. Otávio", VIP, "quer falar com o gerente");
    sac_chegada(sac, "Jéssica", CONVENCIONAL, "quer cancelar o plano");
    sac_chegada(sac, "Priscila", GESTANTE, "sinal some dentro de casa");
    sac_chegada(sac, "Seu Agenor", IDOSO, "o técnico não apareceu");
    sac_chegada(sac, "Wesley", CONVENCIONAL, "fatura veio em dobro");
    sac_chegada(sac, "Dona Cida", IDOSO, "controle remoto parou");
    avisar("8 clientes ligaram ao mesmo tempo (5 prioritários, 3 convencionais).\n");
}

static void acao_chamar(Sac *sac)
{
    Cliente c;

    switch (sac_chamar_proximo(sac, &c)) {
    case SAC_OK:
        avisar("\"Escuro, bom dia! Com quem eu falo?\"\n");
        avisar("%s saiu da fila %s e está no guichê.\n", c.nome,
               sac_tipo_prioritario(c.tipo) ? "prioritária" : "convencional");
        passar_tempo(sac, MINUTOS_CHAMAR, 1);
        break;
    case SAC_OCUPADO:
        avisar("O guichê está ocupado.\n");
        break;
    default:
        if (simulacao_do_dia && !dia_encerrado()) {
            /* Fila vazia: o relógio anda até o telefone tocar ou o dia acabar. */
            avisar("Ninguém na fila. Hora do café.\n");
            while (!dia_encerrado() && total_esperando(sac) == 0) {
                passar_tempo(sac, 1, 1);
            }
        } else {
            avisar("Nenhum cliente aguardando. Milagre.\n");
        }
        break;
    }
}

static void acao_finalizar(Sac *sac)
{
    Cliente c;

    if (sac_atual(sac, &c) != SAC_OK) {
        avisar("Não há ninguém no guichê.\n");
        return;
    }
    sac_finalizar(sac);
    avisar("Problema de %s resolvido. \"A Escuro agradece a sua ligação.\"\n", c.nome);
    passar_tempo(sac, MINUTOS_RESOLVER, 1);
}

static void acao_transferir(Sac *sac)
{
    Cliente c;

    if (sac_atual(sac, &c) != SAC_OK) {
        avisar("Não há ninguém no guichê para transferir.\n");
        return;
    }
    if (sac_transferir(sac) != SAC_OK) {
        avisar("Erro ao transferir.\n");
        return;
    }
    avisar("\"Vou estar transferindo o(a) senhor(a) para o setor responsável.\"\n");
    avisar("%s voltou para o FIM da fila %s.\n", c.nome,
           sac_tipo_prioritario(c.tipo) ? "prioritária" : "convencional");
    avisar("~ %s ~\n", frase_de_espera());
    passar_tempo(sac, MINUTOS_TRANSFERIR, 1);
}

/**
 * Chama e resolve, um por vez, todos os que estavam esperando, e mostra a
 * ordem de chamada produzida pela regra 2 para 1. Com a simulação do dia
 * ligada o relógio anda a cada cliente, e quem ligar nesse meio tempo entra
 * na fila normalmente.
 */
static void acao_atender_todos(Sac *sac)
{
    Cliente c;
    int ordem = 0;
    int chegaram = 0;
    int restam = total_esperando(sac);

    if (sac_atual(sac, &c) == SAC_OK) {
        sac_finalizar(sac); /* conclui quem já estava no guichê */
        chegaram += passar_tempo(sac, MINUTOS_RESOLVER, 0);
    }
    while (restam > 0 && sac_chamar_proximo(sac, &c) == SAC_OK) {
        restam--;
        ordem++;
        if (ordem == 1) {
            avisar("Ordem de chamada (regra: %d prioritários para 1 convencional):\n",
                   SAC_REGRA_PRIORITARIOS);
        }
        avisar("  %2d. %s  %s (%s)\n", ordem,
               sac_tipo_prioritario(c.tipo) ? "PRIORITÁRIO " : "CONVENCIONAL", c.nome,
               sac_nome_tipo(c.tipo));
        sac_finalizar(sac);
        chegaram += passar_tempo(sac, MINUTOS_CHAMAR + MINUTOS_RESOLVER, 0);
    }
    if (ordem == 0) {
        avisar("Não há ninguém nas filas.\n");
    }
    if (chegaram == 1) {
        avisar("Enquanto isso, 1 ligação nova entrou na fila.\n");
    } else if (chegaram > 1) {
        avisar("Enquanto isso, %d ligações novas entraram na fila.\n", chegaram);
    }
}

int main(void)
{
    Sac *sac;
    int opcao;
    int encerrado_antes;

    preparar_terminal();
    srand((unsigned)time(NULL));

    sac = sac_criar();
    if (sac == NULL) {
        fprintf(stderr, "Erro: memória insuficiente para criar a central.\n");
        return 1;
    }
    comecar_dia(sac);

    do {
        limpar_tela();
        imprimir_painel(sac);
        if (aviso[0] != '\0') {
            printf("%s", aviso);
            linha();
        }
        aviso[0] = '\0';
        imprimir_menu(sac);

        opcao = ler_inteiro("\n Opção: ");
        encerrado_antes = dia_encerrado();
        switch (opcao) {
        case 1: acao_nova_ligacao(sac);      break;
        case 2: acao_ligacao_aleatoria(sac); break;
        case 3: acao_carregar_exemplo(sac);  break;
        case 4: acao_chamar(sac);            break;
        case 5: acao_finalizar(sac);         break;
        case 6: acao_transferir(sac);        break;
        case 7: acao_atender_todos(sac);     break;
        case 8:
            simulacao_do_dia = !simulacao_do_dia;
            avisar(simulacao_do_dia
                       ? "Simulação do dia ligada.\n"
                       : "Simulação do dia desligada: o relógio parou.\n");
            break;
        case 9:
            if (simulacao_do_dia) {
                escolher_tipo_de_dia();
            }
            sac_destruir(sac); /* libera tudo e começa de novo */
            sac = sac_criar();
            if (sac == NULL) {
                fprintf(stderr, "Erro: memória insuficiente.\n");
                return 1;
            }
            avisar("Central reiniciada. \"O sistema caiu, senhor.\"\n");
            comecar_dia(sac);
            break;
        case 10:
            /* Outro dia: o relógio volta às 8h e quem ficou na fila continua lá. */
            if (!simulacao_do_dia || !dia_encerrado()) {
                avisar("Opção inválida.\n");
                break;
            }
            escolher_tipo_de_dia();
            comecar_dia(sac);
            break;
        case 0: break;
        default: avisar("Opção inválida.\n");
        }
        /* O relógio chegou às 18h nesta ação: mostra o resumo do dia. */
        if (simulacao_do_dia && !encerrado_antes && dia_encerrado()) {
            avisar_encerramento(sac);
        }
    } while (opcao != 0);

    printf("\n A Escuro agradece. Sua nota para este atendimento não será lida.\n");
    sac_destruir(sac); /* libera os elementos das filas e a central */
    return 0;
}
