# app.py — Interface web da Central de Atendimento "Escuro" (Flask + ctypes)
#
# O Python cuida só das rotas e da tela. As filas, a regra 2 para 1 e toda a
# memória ficam na biblioteca em C (libsac), carregada com ctypes.CDLL.
#
# Uso:  python app.py   e abrir http://localhost:5000
from flask import Flask, jsonify, request, render_template
import atexit
import ctypes
import os
import random
import sys
import threading

app = Flask(__name__)

# ── Carregar a biblioteca compartilhada ──────────────────────────────────────
# libsac.so no Linux, libsac.dylib no macOS, libsac.dll no Windows.
_extensao = {"win32": "dll", "darwin": "dylib"}.get(sys.platform, "so")
_lib_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), f"libsac.{_extensao}")
if not os.path.exists(_lib_path):
    sys.exit(f"Biblioteca não encontrada: {_lib_path}\nCompile antes (veja o README).")
lib = ctypes.CDLL(_lib_path)

# ── Constantes: devem ser iguais às de fila.h e sac.h ────────────────────────
TAM_NOME = 64
TAM_MOTIVO = 96
MAX_LISTAGEM = 256

SAC_FILA_CONVENCIONAL = 0
SAC_FILA_PRIORITARIA = 1
SAC_FILA_HISTORICO = 2

SAC_OK = 1
SAC_VAZIO = 0
SAC_OCUPADO = -1
SAC_ERRO = -2

SAC_REGRA_PRIORITARIOS = 2

TIPOS = {0: "Convencional", 1: "VIP", 2: "Idoso", 3: "Gestante"}


# ── Structs: espelhos das structs em C (mesmos campos, mesma ordem) ──────────
class Cliente(ctypes.Structure):
    _fields_ = [
        ("protocolo",      ctypes.c_int),
        ("tipo",           ctypes.c_int),
        ("transferencias", ctypes.c_int),
        ("nome",           ctypes.c_char * TAM_NOME),
        ("motivo",         ctypes.c_char * TAM_MOTIVO),
    ]


class Estatisticas(ctypes.Structure):
    _fields_ = [
        ("na_fila_prioritaria",      ctypes.c_int),
        ("na_fila_convencional",     ctypes.c_int),
        ("resolvidos_prioritarios",  ctypes.c_int),
        ("resolvidos_convencionais", ctypes.c_int),
        ("transferencias",           ctypes.c_int),
        ("prioritarios_seguidos",    ctypes.c_int),
        ("em_atendimento",           ctypes.c_int),
    ]


# ── Definir tipos de retorno e argumentos das funções ────────────────────────
lib.sac_criar.restype           = ctypes.c_void_p      # Sac* → ponteiro opaco
lib.sac_criar.argtypes          = []

lib.sac_destruir.restype        = None
lib.sac_destruir.argtypes       = [ctypes.c_void_p]

lib.sac_chegada.restype         = ctypes.c_int         # protocolo (> 0) ou SAC_ERRO
lib.sac_chegada.argtypes        = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p]

lib.sac_chamar_proximo.restype  = ctypes.c_int         # SAC_OK / SAC_VAZIO / SAC_OCUPADO
lib.sac_chamar_proximo.argtypes = [ctypes.c_void_p, ctypes.POINTER(Cliente)]

lib.sac_espiar_proximo.restype  = ctypes.c_int
lib.sac_espiar_proximo.argtypes = [ctypes.c_void_p, ctypes.POINTER(Cliente)]

lib.sac_atual.restype           = ctypes.c_int
lib.sac_atual.argtypes          = [ctypes.c_void_p, ctypes.POINTER(Cliente)]

lib.sac_finalizar.restype       = ctypes.c_int
lib.sac_finalizar.argtypes      = [ctypes.c_void_p]

lib.sac_transferir.restype      = ctypes.c_int
lib.sac_transferir.argtypes     = [ctypes.c_void_p]

lib.sac_listar.restype          = ctypes.c_int         # quantidade copiada
lib.sac_listar.argtypes         = [ctypes.c_void_p, ctypes.c_int, ctypes.POINTER(Cliente), ctypes.c_int]

lib.sac_estatisticas.restype    = None
lib.sac_estatisticas.argtypes   = [ctypes.c_void_p, ctypes.POINTER(Estatisticas)]

# _sac_ptr: ponteiro C devolvido por sac_criar() — guardado como int do Python.
# Aqui NÃO existe lista-espelho em Python: a tela é montada lendo as filas
# direto do C (sac_listar), então o que aparece é sempre o estado real.
_sac_ptr = lib.sac_criar()

# O Flask atende requisições em paralelo e a estrutura em C não é protegida
# contra isso; cada rota pega esta trava antes de mexer na central.
_trava = threading.Lock()


@atexit.register
def _liberar():
    lib.sac_destruir(ctypes.c_void_p(_sac_ptr))  # free() de todos os elementos


# ── Funções auxiliares ───────────────────────────────────────────────────────
def _para_c(texto, tamanho):
    """str → bytes UTF-8 que caibam no campo de tamanho fixo do C, sem cortar
    um caractere acentuado pela metade."""
    dados = (texto or "").strip().encode("utf-8")[: tamanho - 1]
    return dados.decode("utf-8", errors="ignore").encode("utf-8")


def _cliente_dict(c):
    return {
        "protocolo":      f"2026{c.protocolo:08d}",
        "tipo":           c.tipo,
        "tipo_nome":      TIPOS.get(c.tipo, "?"),
        "prioritario":    c.tipo != 0,
        "transferencias": c.transferencias,
        "nome":           c.nome.decode("utf-8", errors="ignore"),
        "motivo":         c.motivo.decode("utf-8", errors="ignore"),
    }


def _atual():
    c = Cliente()
    if lib.sac_atual(ctypes.c_void_p(_sac_ptr), ctypes.byref(c)) == SAC_OK:
        return _cliente_dict(c)
    return None


def _listar(qual):
    vetor = (Cliente * MAX_LISTAGEM)()
    n = lib.sac_listar(ctypes.c_void_p(_sac_ptr), qual, vetor, MAX_LISTAGEM)
    return [_cliente_dict(vetor[i]) for i in range(n)]


def _estado():
    """Fotografia completa da central, lida do C. Chamar com a trava em mãos."""
    proximo = Cliente()
    tem_proximo = lib.sac_espiar_proximo(ctypes.c_void_p(_sac_ptr), ctypes.byref(proximo))
    numeros = Estatisticas()
    lib.sac_estatisticas(ctypes.c_void_p(_sac_ptr), ctypes.byref(numeros))
    return {
        "prioritaria":  _listar(SAC_FILA_PRIORITARIA),
        "convencional": _listar(SAC_FILA_CONVENCIONAL),
        "historico":    _listar(SAC_FILA_HISTORICO),  # ordem em que foram chamados
        "atual":        _atual(),
        "proximo":      _cliente_dict(proximo) if tem_proximo == SAC_OK else None,
        "regra":        SAC_REGRA_PRIORITARIOS,
        "limite_espera": LIMITE_ESPERA,
        "estatisticas": {campo: getattr(numeros, campo) for campo, _ in Estatisticas._fields_},
    }


def _resposta(mensagem, ok=True, status=200):
    """Toda rota devolve a fala do atendente e o estado novo da central."""
    return jsonify(ok=ok, mensagem=mensagem, estado=_estado()), status


CLIENTES_DE_EXEMPLO = [
    ("Dona Marlene", 2, "internet caiu de novo"),
    ("Kleber",       0, "cobrança de serviço que não pediu"),
    ("Dr. Otávio",   1, "quer falar com o gerente"),
    ("Jéssica",      0, "quer cancelar o plano"),
    ("Priscila",     3, "sinal some dentro de casa"),
    ("Seu Agenor",   2, "o técnico não apareceu"),
    ("Wesley",       0, "fatura veio em dobro"),
    ("Dona Cida",    2, "controle remoto parou"),
]

# Para o botão "Ligação aleatória": (nome, tipo) e os motivos possíveis.
PESSOAS = [
    ("Dona Marlene", 2), ("Seu Agenor", 2), ("Dona Cida", 2),
    ("Seu Valdir", 2), ("Dona Neusa", 2), ("Seu Osvaldo", 2),
    ("Dr. Otávio", 1), ("Dra. Helena", 1), ("Comendador Braga", 1),
    ("Priscila", 3), ("Thaynara", 3), ("Bianca", 3),
    ("Kleber", 0), ("Jéssica", 0), ("Wesley", 0), ("Rosângela", 0),
    ("Maicon", 0), ("Suelen", 0), ("Cleiton", 0), ("Tatiane", 0),
    ("Jonas", 0), ("Érica", 0), ("Rogério", 0), ("Luana", 0),
]

# Com tanta gente esperando, ninguém mais consegue ligar ("linhas ocupadas").
LIMITE_ESPERA = 12
MOTIVOS = [
    "internet caiu de novo", "cobrança de serviço que não pediu",
    "quer falar com o gerente", "quer cancelar o plano",
    "sinal some dentro de casa", "o técnico não apareceu",
    "fatura veio em dobro", "controle remoto parou",
    "pagou e cortaram mesmo assim", "está há 40 minutos na musiquinha",
]


# ── Routes ───────────────────────────────────────────────────────────────────
@app.get("/")
def pagina():
    return render_template("index.html")


@app.get("/estado")
def estado():
    with _trava:
        return jsonify(_estado())


@app.post("/chegada")
def chegada():
    data   = request.get_json(force=True, silent=True) or {}
    nome   = str(data.get("nome", "")).strip()
    motivo = str(data.get("motivo", "")).strip()
    try:
        tipo = int(data.get("tipo", 0))
    except (TypeError, ValueError):
        tipo = -1

    with _trava:
        if not nome:
            return _resposta("Informe o nome do cliente.", ok=False, status=400)
        if tipo not in TIPOS:
            return _resposta("Tipo de cliente inválido.", ok=False, status=400)

        protocolo = lib.sac_chegada(ctypes.c_void_p(_sac_ptr), _para_c(nome, TAM_NOME),
                                    ctypes.c_int(tipo), _para_c(motivo, TAM_MOTIVO))
        if protocolo == SAC_ERRO:
            return _resposta("Falha ao alocar memória.", ok=False, status=500)
        fila = "prioritária" if tipo != 0 else "convencional"
        return _resposta(f"{nome} entrou na fila {fila}. Protocolo 2026{protocolo:08d}.")


@app.post("/aleatoria")
def aleatoria():
    """Uma ligação sorteada. É a rota que a tela chama sozinha, de tempos em
    tempos, quando a simulação do dia está ligada."""
    data = request.get_json(force=True, silent=True) or {}
    motivo = random.choice(MOTIVOS)
    with _trava:
        estado = _estado()
        esperando = estado["prioritaria"] + estado["convencional"]
        if data.get("automatica") and len(esperando) >= LIMITE_ESPERA:
            return _resposta(f"Linhas ocupadas: {LIMITE_ESPERA} na espera, ninguém mais consegue ligar.",
                             ok=False, status=409)
        # De preferência, sorteia alguém que ainda não esteja na central.
        presentes = {c["nome"] for c in esperando + ([estado["atual"]] if estado["atual"] else [])}
        nome, tipo = random.choice([p for p in PESSOAS if p[0] not in presentes] or PESSOAS)
        protocolo = lib.sac_chegada(ctypes.c_void_p(_sac_ptr), _para_c(nome, TAM_NOME),
                                    ctypes.c_int(tipo), _para_c(motivo, TAM_MOTIVO))
        if protocolo == SAC_ERRO:
            return _resposta("Falha ao alocar memória.", ok=False, status=500)
        fila = "prioritária" if tipo != 0 else "convencional"
        return _resposta(f"{nome} ({TIPOS[tipo]}) ligou e entrou na fila {fila}.")


@app.post("/chamar")
def chamar():
    with _trava:
        c = Cliente()
        codigo = lib.sac_chamar_proximo(ctypes.c_void_p(_sac_ptr), ctypes.byref(c))
        if codigo == SAC_OK:
            nome = c.nome.decode("utf-8", errors="ignore")
            return _resposta(f"“Escuro, bom dia! Com quem eu falo?” {nome} saiu da fila e está no guichê.")
        if codigo == SAC_OCUPADO:
            return _resposta("O guichê está ocupado.", ok=False, status=409)
        return _resposta("Nenhum cliente aguardando. Milagre.", ok=False, status=409)


@app.post("/finalizar")
def finalizar():
    with _trava:
        atual = _atual()  # captura o cliente antes — sac_finalizar não o devolve
        if lib.sac_finalizar(ctypes.c_void_p(_sac_ptr)) == SAC_OK:
            return _resposta(f"Problema de {atual['nome']} resolvido. “A Escuro agradece a sua ligação.”")
        return _resposta("Não há ninguém no guichê.", ok=False, status=409)


@app.post("/transferir")
def transferir():
    with _trava:
        atual = _atual()
        if lib.sac_transferir(ctypes.c_void_p(_sac_ptr)) == SAC_OK:
            return _resposta("“Vou estar transferindo para o setor responsável.” "
                             f"{atual['nome']} voltou para o fim da fila.")
        return _resposta("Não há ninguém no guichê para transferir.", ok=False, status=409)


@app.post("/exemplo")
def exemplo():
    with _trava:
        for nome, tipo, motivo in CLIENTES_DE_EXEMPLO:
            lib.sac_chegada(ctypes.c_void_p(_sac_ptr), _para_c(nome, TAM_NOME),
                            ctypes.c_int(tipo), _para_c(motivo, TAM_MOTIVO))
        return _resposta(f"{len(CLIENTES_DE_EXEMPLO)} clientes ligaram ao mesmo tempo.")


@app.post("/nova-central")
def nova_central():
    global _sac_ptr
    with _trava:
        lib.sac_destruir(ctypes.c_void_p(_sac_ptr))  # libera a memória da central anterior
        _sac_ptr = lib.sac_criar()
        return _resposta("Central reiniciada. “O sistema caiu, senhor.”")


if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5000, debug=False)
