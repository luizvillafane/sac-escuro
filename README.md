# Escuro — Central de Atendimento (SAC)

Prova Prática 02 — Estrutura de Dados Aplicada.

- **Aluno:** Luiz Felipe Mendes Villafane Ferro
- **Estrutura de dados:** Fila (FIFO) dinâmica, implementada em C como lista encadeada
- **Aplicação prática:** Central de Atendimento (SAC) com duas filas — prioritária e convencional — escoadas na regra **2 prioritários para 1 convencional**
- **Demonstração:** terminal (Modalidade 1) e interface web em Python/Flask via `ctypes` (Modalidade 2, desafio extra)

> A "Escuro" é uma operadora fictícia, paródia de SAC de telefonia. Não tem relação com nenhuma empresa real.

---

## A aplicação

O atendente (quem usa o programa) recebe ligações e atende um cliente por vez no guichê. O caminho de cada cliente é sempre o mesmo:

```
1. liga  →  2. espera na fila dele  →  3. é chamado no guichê  →  4. entra na ordem de chamada
```

- **VIP, idosos e gestantes** entram na **fila prioritária**; os demais, na **fila convencional**.
- **Chamar próximo** tira um cliente do início de uma das filas (`desenfileirar`), seguindo a regra:
  - a cada **2 prioritários** chamados em sequência, é a vez de **1 convencional**;
  - se uma das filas estiver vazia, a outra é atendida direto.
- **Transferir de setor** ("vou estar transferindo o senhor...") devolve o cliente do guichê para o **fim** da própria fila (`enfileirar` de novo).
- **Resolver problema** conclui o atendimento e libera o guichê.
- Com a **simulação do dia** ligada, a central tem expediente das 8h às 18h e clientes sorteados ligam sozinhos, mais ou menos conforme a hora (até 12 na espera; depois disso as "linhas ficam ocupadas"). Desligada, só entra quem for cadastrado.
- A **ordem de chamada** guarda os últimos 50 clientes chamados. Ela também é uma fila: quando enche, o registro mais antigo é o primeiro a sair.

Exemplo com 5 prioritários (P) e 3 convencionais (C) esperando: a ordem de chamada é `P P C P P C P C`.

### Por que fila?

Atendimento é o caso clássico de FIFO: quem ligou primeiro é atendido primeiro. As duas filas mantêm essa ordem dentro de cada categoria, e a regra 2 para 1 decide apenas **de qual fila** sai o próximo — assim os prioritários passam na frente sem que os convencionais fiquem esperando para sempre.

---

## Estrutura do projeto

```
sac-escuro/
├── fila.h             # Structs (Cliente, Elemento, Fila) e protótipos da fila
├── fila.c             # Implementação da fila dinâmica
├── sac.h              # Central de atendimento: filas + regra 2 para 1
├── sac.c              # Implementação da central
├── main.c             # Demonstração em terminal (Modalidade 1)
├── app.py             # Backend Flask + integração ctypes (Modalidade 2)
├── templates/
│   └── index.html     # Tela da central
├── requirements.txt   # Dependência Python (Flask)
├── Makefile           # Compilação com gcc (Linux/macOS/MinGW)
├── build.ps1          # Compilação no Windows (gcc ou Visual Studio)
├── iniciar.bat        # Liga a versão web no Windows com dois cliques
└── README.md
```

### Funções da fila (`fila.h`)

| Operação            | Função                               | Custo |
|---------------------|--------------------------------------|-------|
| Criação             | `Fila *criar_fila(void)`             | O(1)  |
| Inserção (enqueue)  | `int enfileirar(Fila*, Cliente)`     | O(1)  |
| Remoção (dequeue)   | `int desenfileirar(Fila*, Cliente*)` | O(1)  |
| Consulta (front)    | `int frente_fila(const Fila*, Cliente*)` | O(1) |
| Fila vazia?         | `int fila_vazia(const Fila*)`        | O(1)  |
| Tamanho             | `int tamanho_fila(const Fila*)`      | O(1)  |
| Cópia para exibição | `int copiar_fila(const Fila*, Cliente*, int)` | O(n) |
| Liberação           | `void liberar_fila(Fila*)`           | O(n)  |

Cada cliente fica em um `Elemento` alocado com `malloc` e liberado com `free` ao sair da fila. A `Fila` guarda ponteiros para o `inicio` (de onde se remove) e para o `fim` (onde se insere).

---

## Como executar

### Jeito rápido (Windows)

1. Baixe o `sac-escuro-windows.zip` na página de [Releases](https://github.com/luizvillafane/sac-escuro/releases/latest) e extraia. Ele traz o projeto com o `sac.exe` e a `libsac.dll` já compilados (64 bits).
2. Abra o `iniciar.bat` com dois cliques: ele liga o servidor e abre **http://localhost:5000** no navegador. Na primeira vez ele instala o Flask, o que precisa de internet.
3. Para a versão de terminal, abra o `sac.exe`.

É preciso ter o Python 3 de 64 bits instalado. Em uma cópia sem os arquivos compilados (um `git clone`, por exemplo), o `iniciar.bat` chama o `build.ps1` antes, e aí é preciso ter um compilador de C.

### Modalidade 1 — Terminal (C)

**Linux / macOS**

```bash
gcc -Wall -o sac main.c sac.c fila.c
./sac
```

**Windows (com gcc/MinGW)**

```powershell
gcc -Wall -o sac.exe main.c sac.c fila.c
```

```powershell
.\sac.exe
```

**Windows (sem gcc, com Visual Studio Build Tools)** — o script escolhe o compilador disponível e gera `sac.exe` e `libsac.dll`:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

A tela mostra sempre o painel da central (guichê, as duas filas, a regra e a ordem de chamada) e o menu:

| Grupo       | Opções                                                                 |
|-------------|------------------------------------------------------------------------|
| Chegada     | `1` nova ligação · `2` ligação aleatória · `3` carregar 8 de exemplo   |
| Atendimento | `4` chamar próximo · `5` resolver problema · `6` transferir de setor   |
| Central     | `7` atender todos · `8` liga/desliga a simulação do dia · `9` reiniciar · `0` sair · `10` começar outro dia (aparece depois das 18h) |

O programa abre com a simulação do dia **ligada**. O expediente começa às 08:00 com 3 ligações na espera, e o relógio anda a cada ação de atendimento: chamar gasta 5 minutos, resolver gasta 20 e transferir gasta 5. Enquanto o relógio anda, novas ligações entram; o movimento muda conforme a fase do dia (abertura cheia, manhã tranquila, almoço, pico às 15h) e o tipo de dia (calmo, normal ou segunda-feira, perguntado ao reiniciar e ao começar outro dia). Com as filas vazias, `4` adianta o relógio até o telefone tocar. Às 18:00 o expediente encerra com um resumo, e a opção `10` começa outro dia mantendo quem ficou na fila.

Para ver a regra 2 para 1 de forma controlada: `8` (desliga a simulação do dia), `9` (reinicia), `3` (carrega o exemplo) e `7` (atende todos e lista a ordem de chamada).

### Modalidade 2 — Web (Python + C via ctypes)

**1. Compilar a biblioteca compartilhada**

Linux:

```bash
gcc -shared -o libsac.so -fPIC sac.c fila.c
```

macOS:

```bash
gcc -shared -o libsac.dylib -fPIC sac.c fila.c
```

Windows (gcc/MinGW):

```powershell
gcc -shared -DSAC_BUILD_DLL -o libsac.dll sac.c fila.c
```

(No Windows, `build.ps1` já gera a `libsac.dll`. Com `make` instalado, `make` gera o programa e a biblioteca em qualquer sistema.)

- `-shared`: gera uma biblioteca dinâmica em vez de um executável.
- `-fPIC`: código independente de posição, necessário para bibliotecas dinâmicas no Linux/macOS.

**2. Instalar o Flask**

Linux / macOS:

```bash
python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt
```

Windows:

```powershell
py -m venv .venv
```

```powershell
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
```

No Windows os comandos usam o Python da `.venv` direto, sem ativar o ambiente. Se o comando `py` não existir, use `python` no lugar.

**3. Iniciar o servidor**

Linux / macOS:

```bash
python app.py
```

Windows:

```powershell
.\.venv\Scripts\python.exe app.py
```

Abrir **http://localhost:5000** no navegador. A tela segue os mesmos quatro passos: chegada, filas de espera, guichê e ordem de chamada. A caixa "Simulação do dia" (ligada ao abrir) faz um relógio correr das 8h às 18h em cerca de 3 minutos e meio; o movimento muda conforme a hora (abertura cheia, manhã tranquila, almoço, pico no meio da tarde) e conforme o tipo de dia escolhido (calmo, normal ou segunda-feira). Às 18h o expediente encerra com um resumo, e quem ficou na fila espera o dia seguinte. Desmarque a caixa para pausar o relógio e cadastrar tudo à mão. O botão "Atender todos automaticamente" chama e resolve um cliente por vez até esvaziar as filas.

> No Windows, pare o servidor (Ctrl+C) antes de recompilar: enquanto o `app.py` roda, a `libsac.dll` fica em uso e não pode ser substituída.

> O Python e a biblioteca precisam ter a mesma arquitetura (ambos 64 bits, por exemplo).

---

## Como a integração C/Python funciona

1. `sac.c` e `fila.c` são compilados como biblioteca dinâmica (`libsac.so` / `.dll`).
2. `app.py` carrega a biblioteca com `ctypes.CDLL` e declara `restype`/`argtypes` de cada função.
3. As structs `Cliente` e `Estatisticas` são espelhadas em Python com `ctypes.Structure` (mesmos campos, mesma ordem).
4. O ponteiro `Sac*` devolvido por `sac_criar()` é guardado em Python como ponteiro opaco (`c_void_p`).
5. Cada rota Flask chama uma função C e devolve o estado em JSON; a página atualiza a tela com `fetch`.

| Rota                 | Função em C            | O que faz                                  |
|----------------------|------------------------|--------------------------------------------|
| `GET /estado`        | `sac_listar`, `sac_espiar_proximo`, `sac_estatisticas` | Lê as filas, o histórico e os números |
| `POST /chegada`      | `sac_chegada`          | Enfileira um cliente                       |
| `POST /aleatoria`    | `sac_chegada`          | Enfileira um cliente sorteado (usada pela simulação do dia) |
| `POST /chamar`       | `sac_chamar_proximo`   | Desenfileira seguindo a regra 2 para 1     |
| `POST /transferir`   | `sac_transferir`       | Cliente do guichê volta ao fim da fila     |
| `POST /finalizar`    | `sac_finalizar`        | Conclui o atendimento                      |
| `POST /exemplo`      | `sac_chegada` (8x)     | Carrega clientes de exemplo                |
| `POST /nova-central` | `sac_destruir` + `sac_criar` | Libera tudo e recomeça               |

Não há lista-espelho em Python: a tela é montada lendo as filas direto do C (`sac_listar` percorre a lista encadeada e copia os clientes para um vetor), então o que aparece é sempre o estado real da estrutura.

| Tipo C       | Tipo ctypes          |
|--------------|----------------------|
| `Sac*`       | `c_void_p`           |
| `int`        | `c_int`              |
| `const char*`| `c_char_p` (bytes UTF-8) |
| `Cliente*`   | `POINTER(Cliente)`   |
| `char[64]`   | `c_char * 64`        |

---

## Limitações

- O estado vive na memória do processo: ao fechar o programa ou o servidor, as filas são liberadas e os dados somem.
- A interface web usa uma única central compartilhada por todos os navegadores conectados.
- No terminal do Windows, digitar nomes com acento pode não funcionar em consoles antigos (a exibição funciona).
