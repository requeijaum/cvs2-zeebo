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
- No build pós-fix, uma rota HLE por `--keys` chegou a combate Ryu vs. Rolento
  aos 215 s; HUD/First Attack visíveis. Os lutadores apareciam sobrepostos no
  centro sem palco 3D — causa corrigida: o stub fraco `sqrtf` retornava 0 e
  impedia o `sqrtf` de `libm.a`; removido, o palco 3D, os lutadores separados
  (Ryu à esquerda, Morrigan à direita) e o HUD completo aparecem na captura
  default (`$CVS2_DATA/cvs2-m0-default-sqrtfix-215s.bmp`). Não é partida
  completa nem A/B fixa.
- Áudio por `MMD_BUFFER` no HLE: PCM (pico ~0,125), IMA ADPCM (~0,127) e
  MIDI (~0,61); `MMD_FILE_NAME` ficou silencioso nos probes de WAV. O novo
  `audio-probe-midi-pak` também leu `DPWWW/BGM.MID` (45.986 B) do
  `CVS2DISC.PAK` via IFile/PAK e tocou 8 s de captura não silenciosa
  (mean −26,2 dB; peak −6,1 dB). Isso prova o adaptador PAK→MMD_BUFFER no
  HLE, não a música da luta nem o console.

Pendências que bloqueiam o MVP:
- cena de luta visível no HLE, mas ainda sem A/B fixo Linux×HLE da luta nem
  contadores `RD_FRAME` comparados; HUD/portraits têm textos/valores a conferir;
- nenhuma luta completa;
- áudio do jogo não integrado (o adaptador PAK→MMD_BUFFER foi provado com MIDI,
  ainda não há BGM de luta/SFX/voz);
- sem validação física de heap/GLES/input/cadência;
- Timer start-to-start e instrumentação por fase implementados. HLE leve mediu
  ~28 ms; em janela de luta de 70 callbacks, `avg_period_us=242260`,
  `work_ms=16913` (`game_ms=1915`, `rd_submit_ms=14439`, `swap_ms=559`). Falta validar no Zeebo e
  reconciliar lógica de ~59,94 Hz com o limite de 35 FPS exibidos do guia.
- `.mod` padrão de 22,88 MB contra 32 MiB (margem teórica 10,18 MiB), sem
  medição física; `mem16-smoke` separado ainda mede 23.853.932 B;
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
- [x] Clock/RTC M1 com assinaturas corretas; `CVS2_CLOCK` é Unix UTC como
  no Linux, com avanço por `host_time_us()`/frame. HLE: `946684800` →
  2000-01-01 00:00:00, dow 6, Shinobi count 1.577.836.800.
- [x] Input por frame via `CVS2_PRESS` no build de teste: P1 `start`, direções
  e `b1`–`b6`, 5 frames por evento; ignora IHID, usa diretório hashado.
- [x] Referência Linux 0.9.7 e comparação HLE no frame 253 de créditos, com
  clock/input fixos: 295.012/307.200 pixels RGB exatos após normalizar BMP 32/24-bit,
  diferença máxima de canal 1/255; a cena é créditos ATEAM, não luta.
- [ ] `CVS2_DEBUG_FIGHT` ou mecanismo equivalente para entrar direto numa luta
  fixa, sem 195 s de menus;
- [x] M0 rearma o timer start-to-start: mantém 28 ms solicitados e subtrai o
  tempo já gasto no callback; HLE mede janelas de 70 timers/70 `game_waits`,
  média 28.000–28.028 µs. O M0 também registra ticks, swaps e waits do jogo.
- [x] Medir trabalho do callback, game step, submissão GLES e swap. Em combate,
  `rd_submit_ms` dominou; isso mede custo CPU/submissão do backend, não GPU.
- [ ] Reconciliar a lógica DC (~59,94 Hz) com a recomendação de 35 FPS do guia;
  ainda não há decisão nem medição física para separar lógica e apresentação.
- [x] Captura Linux/HLE de créditos, frame 253; [ ] capturar a mesma cena de
  luta e obter contadores `RD_FRAME` (o Linux `CVS2_FRAMELOG` atual não os grava).
- [x] R0: remover `smoke_frame` (~969 KB) do build M1 padrão; teste de smoke
  separado em `mem16-smoke`/`mem16-smoke-run`. O build padrão mede 22.880.236 B,
  o teste smoke 23.853.932 B (diferença medida 973.696 B); `first_frame` fica
  porque é o `RD_FRAME` real do jogo.

Gate R0:
- [x] duas execuções no HLE repetem a mesma captura de boot/menu com hash
  idêntico; a repetição de luta ainda não foi provada;
- [x] log registra timers, game waits, swaps e período efetivo, permitindo
  distinguir ritmo lógico/apresentado no HLE;
- existe evidência de heap no aparelho físico (ou o teste está agendado e
  bloqueando as fases de áudio/memória).

Riscos: `syTmr*` sintético pode mascarar o tempo real; HLE mediu um
`nlWaitVSync` por callback, mas é preciso confirmar no aparelho. A janela pesada
em combate passa muito de 28 ms; a divisão game/submit/swap já está instrumentada.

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

1. Heap físico de 32 MiB com `.mod` padrão de 22,88 MB (margem teórica
   10,18 MiB): medir cedo; mitigar com cache limitado, MP3 (não IMA grande)
   e, se necessário, overlays SA1.
2. Renderer visual: a causa ainda não isolada; mitigar com cena
   determinística + oráculo Linux + caso mínimo RD_SCENE.
3. Áudio: `MMD_FILE_NAME` silencioso em WAV no HLE e limite de 4 objetos;
   mitigar testando MP3 por arquivo, usando `MMD_BUFFER` para IMA e
   validando por captura.
4. Pacing/render: start-to-start está instrumentado; a janela de luta HLE gastou
   `rd_submit_ms=14439` de `work_ms=16913` em `cvs2_rd_gles_draw_frame`. Isso aponta o backend de
   submissão como gargalo no HLE, não identifica tempo de GPU. Ainda falta
   corrigir a cena (stage ausente, personagens sobrepostos), comparar com Linux,
   reconciliar ~59,94 Hz lógico/35 FPS do guia e validar no aparelho.
5. Dispersão de escopo: não adicionar features/modos antes de uma luta
   completa; seguir os atalhos declarados em `todo.md`.
6. Licença: decomp CvS2 é AGPL-3.0; port SA1 não declara licença — usar
   apenas padrões/lições, nunca copiar código.
7. Falsa validação de HLE: heap de 64 MiB e diferenças de IMedia no zeebx
   não provam aparelho; fechar somente com checklist físico.
