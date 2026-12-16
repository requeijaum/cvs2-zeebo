# Organização do repositório

Estado verificado em 2026-12-16, depois da consolidação do port no próprio
fork do decomp. Repositório publicado (público):
`https://github.com/requeijaum/cvs2-zeebo`, com **branch padrão `zeebo-port`**.
`origin` aponta para esse repositório e `upstream` continua apontando para
`gibletto/cvs2-naomi-dc`.

## Arranjo atual

Este diretório é um **único repositório Git**: um fork de
`https://github.com/gibletto/cvs2-naomi-dc.git`, na branch `zeebo-port`.
Não há submódulo nem `.gitmodules`. O clone foi des-profundado
(`git fetch --unshallow upstream`) para o push levar o histórico completo do
decomp; `git rev-parse --is-shallow-repository` retorna `false`.

```text
.                       raiz do fork (decomp + docs + port Zeebo)
├── README.md           README do projeto (port); o README original do
│                       upstream foi preservado em docs/README-upstream.md
├── todo.md             fila acionável de tarefas
├── roadmap.md          plano por fases e gates
├── docs/               estudos, plano, MVP, assets e documentação do port
├── ports/port/zeebo/   applet BREW, backend GLES, PAK/IFile, probes e tools
├── ports/, src/, ...   código e documentação originais do decomp (AGPL-3.0)
└── upstream remoto     `upstream` do Git continua apontando para gibletto
```

O `.git` (movido do antigo `upstream/`) é o histórico do decomp; portanto
`git log` continua mostrando o histórico original e a branch `main` pode
acompanhar o upstream. O trabalho do port entra na branch `zeebo-port`:

```sh
git branch -vv
# main       -> upstream/main (6a1b6c2, branch pristine do upstream)
#* zeebo-port -> origin/zeebo-port (commits do port; default no GitHub)
```

Para sincronizar com o decomp original sem sujar a branch do port:

```sh
git fetch upstream
git rebase upstream/main     # na branch zeebo-port, se quiser rebasear
```

## Por que repo único (e não submódulo)

- O código do port (`ports/port/zeebo/`, `rd_list.h`, `stub_values.tsv`) já
  vive dentro da árvore do decomp. Separar em repo de docs + submódulo
  exigiria dois commits/push por mudança e um pin de submódulo a cada
  atualização de docs ou código.
- Um repo único evita `.gitmodules`, gitlink, clone `--recursive` e o erro
  clássico de clonar docs de uma revisão e código de outra.
- O fork preserva a proveniência AGPL-3.0 e permite continuar sincronizando
  com `gibletto/cvs2-naomi-dc` pela branch `main`/remoto `upstream`.
- O tamanho é adequado para GitHub (~63 MB com o histórico completo, maior
  arquivo rastreado ~1,7 MB; sem necessidade de Git LFS).

## O que foi movido para fora do repositório

As conversas pessoais que originaram o projeto **não são versionadas**.
Cópias locais estão em um diretório irmão fora do repo, por exemplo
`../cvs2-zeebo-private/notes/qwen-chat-export.txt` e
`../cvs2-zeebo-private/notes/chat-export-1797373438327.json`.

Elas saíram do repositório; o README apenas menciona que o brief original é
uma conversa não versionada. Se quiser publicá-las no futuro, copie de volta
para `docs/` (ou `notes/` fora do controle de versão) de forma consciente.

## .gitignore

O `.gitignore` da raiz foi fundido com o `.gitignore` do upstream e mantém as
regras para:

- build local (`build/`, `build-*/`, `.o`, `.mod`, `.elf`, `.mif`);
- logs, BMP, `__pycache__/`, `.pyc`;
- imagens/dados de jogo (`*.chd`, `*.pak`, `*.cue`, `*.gdi`, `roms/`, `disc/`);
- capturas/áudio gerados na raiz (`/*.wav`, `/*.png`, `/*.jpg`);
- segredos locais óbvios (`.env`, `*.key`, `*.pem`, `id_ed25519*`).

O `.gitignore` já existente do upstream foi preservado; ele não ignora
`ports/port/data/art/truelove.wav` (arquivo rastreado do upstream) porque a
regra de áudio é `/*.wav`, restrita à raiz. Também existe
`ports/port/zeebo/.gitignore` para artefatos gerados dentro do diretório do
port.

## Antes de publicar

- [x] Organização consolidada neste repositório: código do port, docs,
      `README.md`, `todo.md`, `roadmap.md` e `.gitignore` estão na branch
      `zeebo-port`, no mesmo histórico do fork.
- [x] Repositório criado e publicado em `https://github.com/requeijaum/cvs2-zeebo`
      (`origin`), com `zeebo-port` como branch padrão e `main` preservando o
      commit do upstream. `git status` limpo.
- [ ] Conferir que não entraram artefatos:
      `git ls-files | grep -Ei '\.(mod|elf|o|pak|chd|cue|gdi|bmp|log)$'`
- [x] Caminhos absolutos pessoais sanitizados nos arquivos versionados;
      os caminhos reais desta máquina ficam em
      `ports/port/zeebo/local.mk` (ignorado pelo git) e podem ser
      sobrescritos por `VENDOR=`, `OUT=`, `GAME_OBJ=`, `GAME_DEFSYMS=`,
      `ZEEBX=` e `CVS2_DATA=`.
- [x] Workflows do upstream removidos (`.github/workflows/`): não se aplicam
      ao port Zeebo e rodariam builds de 3DS/PSP/PC no fork.
- [ ] Manter o aviso AGPL-3.0 no README/LICENSE; o código do decomp é
      AGPL-3.0 e o port é derivado dele.

## Observação sobre docs antigos

Os estudos (`docs/study-*.md`, `docs/m1-memory-map.md`, etc.) são um diário
técnico das rodadas; alguns ainda citam caminhos locais genéricos
(`~/cvs2_data/...`, `~/projects/...`) que são exemplos de ambiente e não
fazem parte do código. Os caminhos de código do repositório foram ajustados
para a raiz do fork (`ports/port/zeebo/`, `src/`, etc.).
