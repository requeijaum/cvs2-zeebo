# CvS2 Zeebo — Roadmap

Objetivo: chegar a um **vertical slice jogável** do CvS2 Dreamcast no Zeebo
e, em seguida, fechar o MVP definido em `docs/mvp-definition.md` com
validação no aparelho físico. A fila detalhada de tarefas está em `todo.md`;
as lições do port SA1→Zeebo estão em `docs/study-04-sa1-zeebo-lessons.md`.

## Definição de pronto do MVP

- Applet BREW `.mod` carregado e executado pelo pipeline oficial (SDK oficial
  BREW/Zeebo, não ZSDK).
- Versão Dreamcast JP, partindo de `dc_program`; sem arcade/NAOMI no MVP.
- Caminho jogável por menus/seleção até uma luta local 1P vs CPU.
- Seis ataques + direcional mapeados no Z-Pad/IHID; dois jogadores locais
  se o mapeamento físico validar sem macros.
- Saída 640×480 em GLES 1.0-CM realmente disponível no aparelho.
- Áudio de luta e música do jogo emitidos pelo caminho BREW e verificados
  por captura.
- Uma luta completa termina sem travar, repetível por script de input.
- Validado no `zeebx` e, como critério final, no Zeebo físico.

Fora do MVP: NAOMI/arcade, netplay, placa de serviço, modos secundários,
VMU/save persistente (usar unlock-all/opções de teste se necessário),
polimento de frente e recursos que não servem à luta. Não se corta lógica
ou conteúdo da versão DC; corta-se escopo de validação.

## Estado de partida

Concluído e comprovado no HLE:
- M0 BREW/EGL/GLES 1.0-CM/IHID com `.mod` oficial, `AEEMod_Load` em 0 e
  zero VFP.
- M1: arena DC de 16 MiB relocável, PAK/IFile, shim `gdFs*`, ADXF sobre
  IFile, `dc_init` lendo `1ST_READ.BIN` (2.387.249 B, FNV `c8013fd9`),
  `dc_program.reloc` com 1.874 slots, corrotina do jogo e loop por timer.
- O jogo chega a HUD/banner FIGHT via Start/B1 (~205 s) sem fault.
- Áudio por `MMD_BUFFER` no HLE: PCM (pico ~0,125), IMA ADPCM (~0,127) e
  MIDI (~0,61); `MMD_FILE_NAME` ficou silencioso nos probes de WAV.

Pendências que bloqueiam o MVP:
- palco preto ou distorcido; HUD/portraits com artefatos;
- nenhuma luta completa;
- áudio do jogo não integrado;
- sem validação física de heap/GLES/input/cadência;
- timer de 28 ms rearmado no fim do callback (pacing incorreto);
- `.mod` de 23,85 MB contra 32 MiB de heap (margem teórica ~9,7 MB) e
  buffers de debug no BSS;
- capturas não determinísticas (seleção de palco/personagens varia).

## Estratégia

O projeto já tem infraestrutura suficiente; o risco agora é dispersão em
probes e otimizações prematuras. A ordem é:

1. **Medir e congelar** uma cena de luta determinística.
2. **Corrigir o caminho visual** contra um oráculo Linux do mesmo frame.
3. **Integrar áudio por atalho de transcodificação** (MP3/IMA), sem AICA.
4. **Fechar a luta completa** e o input.
5. **Medir performance/heap** e só então otimizar ou criar overlays.
6. **Validar no Zeebo físico** e fechar gates de release.

## Fases

### Fase R0 — Linha de base, determinismo e pacing

Objetivo: todo experimento passa a ser comparável e o tempo do jogo passa a
ser medido corretamente.

Entregáveis:
- clock/RTC fixo no build Zeebo, equivalente ao `CVS2_CLOCK` do Linux;
- input por número de frame (estilo `CVS2_PRESS`);
- `CVS2_DEBUG_FIGHT` ou mecanismo equivalente para entrar direto numa luta
  fixa, sem 195 s de menus;
- agendador de timer com período contado do início do tique e acumulador
  de fração (16/17/17/16 ms) se a lógica pedir 60 Hz;
- telemetria de jogo/GL/swap/quadros/período do timer/RAM;
- captura de referência no Linux 0.9.7 para o mesmo frame N;
- remoção do `smoke_frame` (~969 KB) do build de release (o `first_frame`
  de `rd.c` é o RD_FRAME real do jogo e fica).

Gate R0:
- duas execuções no HLE mostram a mesma cena no mesmo frame lógico;
- log distingue Hz lógico de Hz apresentado;
- existe evidência de heap no aparelho físico (ou o teste está agendado e
  bloqueando as fases de áudio/memória).

Riscos: `syTmr*` sintético pode mascarar o tempo real; confirmar quantos
`nlWaitVSync` o jogo consome por quadro antes de ajustar o período.

### Fase R1 — Renderer: vertical slice visual

Objetivo: fazer palco, personagens e HUD aparecerem reconhecíveis na cena
determinística, sem tentar fidelidade completa ainda.

Entregáveis:
- teste isolado de quad/triângulo `RD_SCENE` com o mesmo estado/paleta/UV
  do jogo, comparado ao decode/contrato de referência;
- correção da causa de UV/textura/interpolação (o probe de centroide na CPU
  deu 2.781/2.784 amostras RGB565 não pretas, mas a saída GL ficou preta com
  UV original);
- alinhamento do caminho de projeção `RD_SCENE` ao contrato de
  `rd_gl1.c`/`rd_soft.c` (guard band, clip, depth e `w` só depois de
  entender a divergência);
- separação explícita de `RD_FRONT`/HUD/sprites e testes de ordem/depth;
- cache de estado GL e batching por estado/textura; redução mensurável de
  `DrawArrays`/`BindTexture`/`TexParameter` por quadro;
- upload de textura mais barato (16 bits quando a fonte for 16 bits; cache
  com limite em bytes; alpha bleed se cutout aparecer sujo).

Gate R1:
- captura do HUD e do palco reconhecível no mesmo frame da referência
  Linux;
- A/B de um parâmetro do renderer produz diff explicável;
- contagem de chamadas GL por frame reduziu sem mudar a imagem.

Atalhos permitidos nesta fase: sem fog, sem mipmaps, sem paletted nativo,
sem deep-triangle splitting/two-pass alpha; alpha simples/basic está
aceitável se a imagem for legível.

### Fase R2 — Áudio do jogo

Objetivo: ter música de luta e alguns SFX/vozes tocando pelo caminho BREW,
sem portar AICA.

Entregáveis:
- confirmação do alvo: `ADX_ST00.BIN` (stream 537, `song_tbl[0]`), não
  `DPWWW/BGM.MID`;
- conversor host `ADX_STxx.BIN` → MP3 128k estéreo; se houver laço no
  header, gerar `nome.mp3` + `nome_lp.mp3` encadeados em `MM_STATUS_DONE`;
- teste do caminho MP3 por arquivo (`MMD_FILE_NAME`) no zeebx;
- curtos/vozes em IMA ADPCM mono 22.050 Hz via `MMD_BUFFER`;
- SFX de `DPETC/DP2SOUND.MLT` (SMLT) renderizados no host e tocados como
  clips IMA (conceito do `sfx_render` do SA1);
- shim mínimo de `ADXT_*`/`sdMidi*` e pool de até 4 objetos codificados;
- validação por WAV capturado + correlação, não por retorno de Play; usar
  `CVS2_WAV` do Linux como referência quando a rota for a mesma.

Gate R2:
- música de luta audível/capturada, com laço funcionando;
- pelo menos um SFX e um curto/voz simultâneos sem estourar o pool e sem
  queda de quadros atribuível ao áudio;
- memória medida cabe no orçamento;

Riscos: `MMD_FILE_NAME` silencioso em WAV no HLE; caminho MP3 precisa ser
testado, e a alocação de `IMedia`/buffers pode exigir folga de `.mod`.

### Fase R3 — Luta completa e entrada

Objetivo: fechar o vertical slice jogável.

Entregáveis:
- mapeamento final dos seis ataques + direcional no Z-Pad/IHID, com holds
  e bordas validados;
- luta 1P vs CPU completa por script determinístico, sem fault;
- HUD funcional e transições de menu/seleção no caminho normal do MVP;
- se necessário, opções de unlock/teste via configuração de teste, sem
  criar save/VMU novo.

Gate R3:
- uma luta inteira termina (KO/tempo) em HLE com imagem e áudio;
- repetível; log sem traps/faults inesperados;
- caminho normal via menus seleciona personagens consistentes.

### Fase R4 — Memória e performance

Objetivo: garantir que o slice cabe e roda no aparelho; só otimizar com
medição.

Entregáveis:
- perfil de CPU ARM11 sem VFP (soft-float, NL/matemática, colisão) com
  `zeebx`/amostragem de PC;
- perfil de chamadas GL por quadro;
- cache de textura com teto em bytes e métricas de texturas vivas/KB;
- remoção de buffers de debug restantes e, se necessário, overlays no padrão
  SA1 (`IMemCache1`/dados por área) — somente se o heap físico exigir;
- `HOTOPT`/flags de otimização validados sem mudar imagem.

Gate R4:
- heap físico com margem medida durante a luta;
- tempo por quadro conhecido com separação jogo/GL/swap;
- nenhuma regressão de imagem/áudio após otimizações.

### Fase R5 — Validação física e release

Objetivo: fechar o MVP de acordo com `docs/mvp-definition.md`.

Entregáveis:
- checklist físico preenchido em `docs/checklist-teste-zeebo-fisico.md`
  (heap, áudio, controles, GLES/watchdog, duração de 10 min, cena mais
  pesada);
- `check.sh` do CvS2 passando: build, VFP, testes host, smoke GLES/IHID,
  frame determinístico/hash;
- build manifest/hash do `.mod` e dos dados usados, instalados na mesma
  revisão (adaptação do `keep_build` do SA1);
- pacote de teste reproduzível fora do repositório.

Gate R5:
- MVP executado no Zeebo físico conforme definição acima, com evidência de
  cada item e relatório de pendências conhecidas.

## Dependências e paralelismo

- R1 (visual) e R2 (áudio) podem correr em paralelo depois de R0, desde que
  ambos usem a mesma cena/clock determinísticos.
- R4 começa com telemetria de R0; o perfil pode iniciar assim que houver
  uma cena estável, mas otimizações de jogo/render só depois de R1/R3.
- Overlays só são acionados por medição física (R0/R4), não por palpite.

## Riscos principais

1. Heap físico de 32 MiB com `.mod` de 23,85 MB: medir cedo; mitigar com
   remoção de BSS de debug, cache limitado, MP3 (não IMA grande) e, se
   necessário, overlays SA1.
2. Renderer visual: a causa ainda não isolada; mitigar com cena
   determinística + oráculo Linux + caso mínimo RD_SCENE.
3. Áudio: `MMD_FILE_NAME` silencioso em WAV no HLE e limite de 4 objetos;
   mitigar testando MP3 por arquivo, usando `MMD_BUFFER` para IMA e
   validando por captura.
4. Pacing: lógica do CvS2 ~59,94 Hz contra timer de 28 ms; corrigir com
   acumulador/período do início do tique e medir.
5. Dispersão de escopo: não adicionar features/modos antes de uma luta
   completa; seguir os atalhos declarados em `todo.md`.
6. Licença: decomp CvS2 é AGPL-3.0; port SA1 não declara licença — usar
   apenas padrões/lições, nunca copiar código.
7. Falsa validação de HLE: heap de 64 MiB e diferenças de IMedia no zeebx
   não provam aparelho; fechar somente com checklist físico.
