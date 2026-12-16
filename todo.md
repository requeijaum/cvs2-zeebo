# CvS2 Zeebo — TODO

Síntese das análises críticas e das lições do port SA1→Zeebo
(`docs/study-04-sa1-zeebo-lessons.md`). Este arquivo é a fila de trabalho
acionável; o plano por fases está em `roadmap.md`.

Legenda de prioridade:
- P0: destrava o MVP ou evita retrabalho grave
- P1: necessário para o vertical slice / qualidade mínima
- P2: importante depois do vertical slice
- P3: polimento / fora do MVP inicial

## Estado atual (resumo honesto)

- [x] M0 BREW/EGL/GLES/IHID e M1 com arena DC de 16 MiB, PAK/IFile, ADXF e
  IHID→PDS funcionam no HLE.
- [x] O jogo chegou ao HUD/banner FIGHT via Start/B1 (~205 s) em um build HLE
  anterior à correção de pacing; esse tempo não é a cadência do build atual.
- [x] O timer M1 agora rearma start-to-start: desconta o trabalho do callback
  do pedido de 28 ms. No HLE, janelas leves de 70 timers mediram ~28.000 µs e
  `game_waits` igual a timers; 10,016 s virtuais deram 355 timers/356 swaps.
- [x] No build pós-correção, a rota HLE por `--keys` chegou a combate Ryu vs.
  Rolento aos 215 s, com HUD/“First Attack”; os lutadores aparecem sobrepostos
  no centro, sem palco 3D e com seam vertical. Não houve partida completa.
  Captura: `$CVS2_DATA/cvs2-m0-pacing-profile-215s.bmp`.
- [x] Cena de luta corrigida no HLE: o stub fraco `sqrtf` (retornando 0)
  sombreava `libm.a` e zerava `nlUnitVector`/`nlLookAt`; removido, o palco 3D,
  os lutadores nas posições certas (Ryu à esquerda, Morrigan à direita) e o
  HUD completo aparecem. Captura default:
  `$CVS2_DATA/cvs2-m0-default-sqrtfix-215s.bmp`.
- [ ] Luta completa do início ao fim sem travar.
- [ ] Áudio do jogo integrado (música e SFX) e verificado por captura.
- [ ] Validação no Zeebo físico (heap, GLES, input, cadência).
- [ ] Build/artefato release reprodutível.
- Fatos de tamanho do build M1 padrão sem smoke: `.mod` 22.880.236 B; ELF
  `.text` 1.894.924 B, `.rodata` 139.192 B, `.data` 240.984 B,
  `.bss` 20.585.832 B (16 MiB de arena + 3.808.616 B fora dela). Contra
  32 MiB de heap teórico, sobram 10.674.196 B (10,18 MiB), ainda sem
  medir no console físico.

## P0 — Destravar e medir

- [ ] P0-1. Cena determinística A/B
  - [x] Implementar o clock M1 com assinaturas reais `syRtcInit`,
    `syRtcGetDate(SYS_RTC_DATE*)` e `syRtcDateToCount`. O teste pode receber
    `CVS2_CLOCK` (segundos Unix UTC, como o Linux); valores fixos ficam em
    `mem16-clock-<epoch>/` e avançam por `host_time_us()`/frame, não por parede.
    Zeebx confirmou `946684800` → `2000-01-01 00:00:00`, dow=6, count=1577836800.
  - [x] Substituir input físico por script de frames `CVS2_PRESS` no build de
    teste: P1 `start`, direções e `b1`–`b6`, cada evento por 5 frames; o
    script ignora IHID e fica em diretório com hash próprio. `test-frame-input`
    passa; no HLE, `100:start` gerou press em frame 100 e release em 105.
  - [x] Gerar captura Linux 0.9.7 com `CVS2_CLOCK=946684800`, `CVS2_FPS=36`,
    `CVS2_FRAMES=253`, `CVS2_PRESS=100:start` e `CVS2_SHOT=100,253` (`--dc`,
    renderer soft). Saída em `$CVS2_DATA/cvs2-linux-ref-fixedclock-100start-253f/`;
    `frame.log` é o caminho passado a `CVS2_FRAMELOG` e registra hash FNV
    `2482E08D` no frame 253.
  - [x] Comparar esse BMP com o HLE de clock/input fixos: Linux apresentou 253
    frames e o serial HLE registrou 253 `SwapBuffers`. São créditos ATEAM, não
    luta. Após normalizar BMP 32/24-bit, 295.012/307.200 pixels RGB coincidem;
    erro absoluto médio por canal 0,0288/255, máximo 1. É uma comparação forte
    do frame de créditos, não valida renderer de combate.
  - [x] Repetir no HLE uma captura de boot/menu de 10 s com clock fixo e o
    mesmo script: dois BMPs finais tiveram SHA-256 idêntico
    (`3a16aaafdcc8b728778c1846547088e734e81f7a5e9506b3a32573fe4f109801`).
  - [x] Uma rota HLE pós-fix com `--keys` chegou a combate Ryu vs. Rolento
    aos 215 s; o frame mostra First Attack, lutadores sobrepostos no centro,
    stage preto e seam vertical. Captura em
    `$CVS2_DATA/cvs2-m0-pacing-profile-215s.bmp` (não é A/B determinístico).
  - [x] No frame normal de `waits=4410`, estado de jogo: `stage_type=4`,
    `Sys->first_attack=1`, `stage_head=31`, `scene_head=260`, `effect_head=233`;
    `PLAYER_WORK.xyz.x` foi -91/+100 (16.16), não uma posição coincidente.
    Diagnóstico RD registrou milhares de `RD_SCENE`, mas isso não explica o pixel.
  - [x] Em outra rota HLE (`stage_type=6`), 12 works `in_screen` de `list=7`
    apontavam para `stage_head`. A sonda solid-scene pula FRONT/SPRITE e força
    cores por lista (RD_TRANS verde); mostrou só formas tipo HUD, sem palco.
    É uma visualização artificial, não a saída normal do jogo.
  - [x] Causa do colapso central localizada: `sqrtf` era um stub fraco em
    `cvs2_game_stubs.c` com protótipo `int(void)` retornando 0; por estar no
    mesmo objeto, satisfazia o símbolo e impedia puxar o `sqrtf` forte de
    `libm.a`. `nlUnitVector` via n=0 e não normalizava; em `nlLookAt`, `f` e
    `u` ficavam escalados pela distância da câmera (~720) enquanto `r` caía no
    fallback `(1,0,0)`; `nl_cnv_proj_pers` estava correta. Efeito: x da cena
    comprimido ~720× em torno de 320 px (histograma diagnóstico: 87–93% dos
    vértices em x∈[240,400)), enquanto y/HUD (RD_FRONT) ficavam corretos.
  - [x] Removido o stub de `sqrtf`; o ELF passa a ter `sqrtf` de `libm.a`
    (`T sqrtf` → `__ieee754_sqrtf`). Também saíram os stubs fracos de
    `sprintf`/`vsprintf`/`abs`/`strcat`/`strchr`/`strcspn`/`strncpy`/`strstr`,
    substituídos por implementações em `cvs2_brew_libc_probe.c` (formatter
    mínimo com largura/precisão/flags). Captura default de 215 s mostra palco
    de deserto 3D, Ryu/Morrigan separados e HUD completo.
  - [ ] Capturar uma luta fixa no Linux e no HLE, alinhar o mesmo frame lógico e
    comparar a imagem. `CVS2_FRAMELOG` traz hash/perf/I/O, não contadores `RD_FRAME`;
    a comparação desses contadores segue aberta.

  - Critério de pronto: duas execuções no HLE chegam ao mesmo palco,
    personagens e frame; a troca de um parâmetro do renderer produz diff
    atribuível, não uma cena nova.

- [ ] P0-2. Pacing e telemetria de quadro
  - [x] Confirmar no HLE que `game_probe_frame_count()` cresce uma vez por
    timer: em cinco janelas de 70 callbacks, `timers=70` e `game_waits=70`.
  - [x] Corrigir o agendador para período start-to-start: o callback mede
    `GETUPTIMEMS()` no início e rearma com `max(1, 28 ms - trabalho do callback)`.
    O pedido continua 28 ms; não mudei para 60 Hz.
  - [x] Adicionar telemetria de timer a cada 70 callbacks: ticks, swaps,
    waits do jogo, tempo da janela, período médio medido e período solicitado.
  - [x] Separar tempo de callback, game step, submissão `cvs2_rd_gles_draw_frame`
    e `eglSwapBuffers`. No HLE pós-fix, janela da luta em `waits=4410`:
    70 timers/70 swaps, `avg_period_us=242260`, `work_ms=16913`
    (`game_ms=1915`, `rd_submit_ms=14439`, `swap_ms=559`). RD submit = custo da
    função CPU/submissão no HLE, não tempo exclusivo de GPU.
  - [ ] Reconciliar a lógica DC (~59,94 Hz) com a recomendação do guia de 35 FPS
    exibidos; não afirmar 60 FPS nem escolher split logic/presentation antes de
    validar no Zeebo físico. HLE 10,016 s: 355 timers/356 swaps (~35,5/s),
    média de janela ~28 ms; isso não é medição do console.
  - Critério de pronto: log permite distinguir período solicitado/efetivo e
    separar pacing, CPU do jogo, submissão GL e swap, com o limite físico validado.

- [ ] P0-3. Heap físico e orçamento real
  - [ ] Rodar o build atual no Zeebo físico e capturar `GETRAMFREE`
    (`livre`, `total`, `maior bloco`) depois do EGL, depois do boot do
    jogo e durante uma luta.
  - [ ] Registrar build/hash exato e layout instalado; seguir o modelo do
    checklist físico do SA1 e criar o equivalente do CvS2 em
    `docs/checklist-teste-zeebo-fisico.md` (heap, áudio, controles, GLES,
    evidência; log em arquivo/serial, não só DBGPRINTF transitório).
  - [ ] Anotar mínimo livre e maior bloco ao longo de uma sessão de 10 min.
  - [ ] Gravar o log de boot/cena em `udata/` ou serial conforme o método do
    SA1 (`prof=1L`/`tprof.log` como referência), sem estourar 64 KB.
  - Critério de pronto: existe uma medição física, não a inferência do HLE
    (o HLE mostra ~64 MiB livres e não prova o heap de 32 MiB).

- [x] P0-4. Enxugar BSS de debug
  - [x] Tirar `smoke_frame` (~969 KB) do build M1 padrão; o objeto
    `cvs2_gles_smoke.o` só entra em `mem16-smoke`/`mem16-smoke-run`.
  - [x] Manter `first_frame` de `rd.c`: ele é o `RD_FRAME` real do jogo,
    não buffer de diagnóstico.
  - [x] Conferir os maiores símbolos BSS: a frame de smoke está ausente no
    ELF padrão; `first_frame`, arena e buffers remanescentes pertencem ao jogo,
    ao PAK ou ao renderer.
  - Evidência: build padrão 22.880.236 B; build `mem16-smoke` 23.853.932 B;
    diferença de módulo medida 973.696 B (inclui o BSS de 969.356 B do frame
    e código/dados do objeto smoke). `AEEMod_Load`=0 e VFP=0 nos dois.

- [x] P0-5. Fechar o probe de áudio por PAK
  - [x] Adicionar `audio-probe-midi-pak` (PAK reader incluído só nesse
    build de probe) e exercitar o caminho `CVS2DISC.PAK` → PAK lookup/read
    via IFile → `MMD_BUFFER` → `AEECLSID_MEDIAMIDI`.
  - [x] Asset `DPWWW/BGM.MID` do PAK (45.986 B); Zeebx executou 8 s, logou
    `PAK buffer bytes=45986`, `SetMediaParm rc=0`, `Play rc=0`; captura
    não silenciosa, mean −26,2 dB / peak −6,1 dB.
  - Critério de pronto do adaptador: PAK e buffer chegam ao IMedia e captura
    tem energia. Isto **não** valida a música de luta (`ADX_ST00.BIN`), o
    mix do jogo nem o console físico.

## P1 — Vertical slice jogável

- [ ] P1-1. Renderer visual: cena base corrigida, faltam A/B e estado GL
  - [x] Causa do colapso central localizada e corrigida: o stub fraco `sqrtf`
    retornava 0 e impediva o `sqrtf` de `libm.a`; `nlUnitVector`/`nlLookAt`
    geravam matriz de visão com x unitário e y/z ~720× (escala da câmera).
    Removido o stub; a cena 3D, os lutadores e o HUD renderizam corretamente.
    Ver P0-1 para os detalhes e capturas.
  - [ ] Diagnosticar o caminho de UV/textura antes de mexer novamente no
    clip global: o probe já viu 2.781/2.784 centroides RGB565 não pretos na
    CPU com UV original, enquanto a saída GL ficava preta e `UV=(0.5,0.5)`
    expunha cinza. Reavaliar agora que a cena 3D aparece.
  - [ ] Fazer um quad/triângulo `RD_SCENE` de referência com o mesmo
    estado, paleta e textura do jogo; comparar upload, `uv_mode`/flip,
    clamp, filtro e coordenadas com o esperado.
  - [ ] Comparar a projeção/clip/depth atual com o contrato de
    `rd_gl1.c`/`rd_soft.c` em uma cena fixa (o `nl_cnv_proj_pers` foi medido
    e confere com a fórmula; falta A/B de contadores `RD_FRAME`).
  - [x] Separar `RD_FRONT`/HUD/sprites do `RD_SCENE`: a sonda solid-scene e os
    histogramas por origem confirmaram que o HUD (FRONT) não era afetado.
  - Critério de pronto: palco + personagens + HUD reconhecíveis no mesmo
    frame de referência; uma mudança de renderer pode ser avaliada por A/B.

- [ ] P1-2. Orçamento e estado de GLES/CPU
  - [ ] Adicionar cache de estado GL no backend (textura ligada, parâmetros
    de filtro/wrap, blend, depth test/mask, pointers e matrizes): evitar
    chamadas repetidas por triângulo.
  - [ ] Agrupar triângulos consecutivos com mesmo estado/textura quando
    possível; medir `DrawArrays`/`BindTexture` no histograma do zeebx.
  - [ ] Subir texturas 16-bit (565/5551/4444) direto quando a fonte for
    16 bits; considerar `OES_compressed_paletted_texture` depois.
  - [ ] Limitar o cache de texturas por bytes (hoje: 32 entradas fixas,
    RGBA8888) e remover a conversão RGBA8888 quando a fonte já for 16 bits.
  - [ ] Implementar alpha bleed para cutout/ARGB4444 se aparecer contorno
    ou cor suja em texels transparentes.
  - [ ] Decidir mipmaps nativos (cadeia completa 0..q até 1×1) só depois
    de a cena base estar correta.
  - Critério de pronto: contagem de chamadas GL por frame cai sem mudar a
    imagem; nenhum pico de alocação RGBA acima do maior bloco livre.

- [ ] P1-3. Áudio real do jogo (atalho SA1: MP3/IMA, sem AICA)
  - [ ] Confirmar o alvo: música de luta é `ADX_ST00.BIN` (stream 537,
    `song_tbl[0]`), não `DPWWW/BGM.MID`.
  - [ ] Converter `ADX_STxx.BIN` para MP3 128k estéreo no host; se o header
    tiver laço, gerar `nome.mp3` + `nome_lp.mp3` e encadear no
    `MM_STATUS_DONE`.
  - [ ] Testar MP3 por arquivo (`MMD_FILE_NAME`) no zeebx; o probe de WAV
    por arquivo ficou mudo, mas o SA1 toca MP3 por arquivo — validar antes
    de descartar esse caminho.
  - [ ] Vozes/efeitos curtos em IMA ADPCM mono 22.050 Hz via `MMD_BUFFER`.
  - [ ] Para `DPETC/DP2SOUND.MLT` (SMLT), renderizar clips no host com o
    backend de som do decomp e tocar por IMA (conceito do `sfx_render` do
    SA1); não portar AICA/ARM7.
  - [ ] Respeitar o limite de 4 objetos codificados (`IMedia`): por
    exemplo 1 música + 1 voz + pool de 2 SFX.
  - [ ] Interceptar `ADXT_*`/`sdMidi*`/chamadas de som do CvS2 com um shim
    mínimo e validar por WAV capturado/correlação, não por log de "play".
  - Critério de pronto: música de luta audível e capturada, pelo menos um
    SFX e uma voz/curto simultâneos sem estourar o pool.

- [ ] P1-4. Entrada, luta e estado
  - [ ] Mapear os seis ataques + direcional no Z-Pad/IHID e confirmar
    holds, bordas e troca de UID como o SA1 fez.
  - [ ] Garantir a luta completa 1P vs CPU sem fault (script repetível).
  - [ ] Adicionar `CVS2_DEBUG_FIGHT=estágio,char1,char2` (ou caminho
    equivalente) para entrar direto numa luta fixa; reduzir a dependência
    de 195 s de navegação de menus.
  - [ ] Só depois considerar saves/VMU; para o MVP, opções de teste/
    unlock-all são suficientes, sem criar sistema novo.
  - Critério de pronto: script de input vence uma luta ou termina um
    round/tempo de forma reproduzível, com HUD funcional.

- [ ] P1-5. Gates de build e regressão
  - [ ] Criar `check.sh` compacto do CvS2: `AEEMod_Load` em 0, zero
    VFP/coproc 10/11, 11 testes de `gen_host_brew.py`, smoke GLES/IHID e
    um frame determinístico.
  - [ ] Adicionar carimbo de flags/versão do build e hash do `.mod`/dados
    usados no teste (modelo `keep_build`/manifest do SA1 adaptado).
  - [ ] Criar um hash de estado do que chega ao GL (ou hash dos
    `RD_FRAME` submetidos) para detectar regressões de desenho sem
    confundir com mudança de timing.
  - Critério de pronto: um comando falha se o port quebrar; referência de
    frame é regenerada só quando a mudança visual é intencional.

## P2 — Consolidação e performance

- [ ] P2-1. Perfil de CPU ARM11 sem VFP
  - [ ] Usar `zeebx --profile`/amostragem de PC e contagem de instruções
    para separar jogo (soft-float, NL/matemática, colisão) de render.
  - [ ] Não declarar gargalo de GPU/fill antes de medir; o SA1 viu ~88% do
    quadro em código do jogo e ~63,7% em soft-float.
  - [ ] Se o jogo for o gargalo, investigar ponto fixo/inteiro em math/NL,
    `-O2` em arquivos quentes e eliminação de chamadas soft-float em
    massa; validar equivalência numérica no host antes de trocar.

- [ ] P2-2. Gerenciamento de textura/memória
  - [ ] Cache de textura com limite em bytes e política de evicção (hoje:
    32 entradas fixas, RGBA8888).
  - [ ] Instrumentar `ttex`-like: texturas vivas, KB RGBA vs 16 bpp,
    uploads por formato.
  - [ ] Avaliar paletted nativo/ATITC só depois de medir ganho e suporte
    real no aparelho.

- [ ] P2-3. Overlays se e somente se o heap não couber
  - [ ] Só se a medição física mostrar que `.mod` + áudio/texturas passa
    de 32 MiB: adotar o padrão SA1 de código/dados por área carregados
    sob demanda com flush via `IMemCache1`.
  - [ ] Preservar `.mod` + overlays/dados do mesmo build em diretórios de
    `keep`, nunca misturar versões.

## P3 — Polimento e extras (fora do MVP inicial)

- [ ] P3-1. Mipmaps nativos completos e filtros finos.
- [ ] P3-2. Fog, offset color, deep-triangle splitting e two-pass alpha.
- [ ] P3-3. Paletted/ATITC e otimizações de upload.
- [ ] P3-4. Dynamic resolution via `eglSetSurfaceScaleQUALCOMM` (só se
  fill for gargalo medido; no SA1 não era).
- [ ] P3-5. Save/VMU persistente, netplay, modos extras e polimento de
  apresentação.

## Atalhos aceitáveis (decisões de escopo)

- [ ] Aceitar conversão offline de assets no host (ADX→MP3/IMA, SFX de
  MLT→IMA) em vez de portar AICA.
- [ ] Aceitar mono/22 kHz para curtos e 128k para música no primeiro
  vertical slice.
- [ ] Adiar mipmaps, fog, paletted nativo, blending perfeito e ordenação
  fina até a cena base/HUD estarem corretos.
- [ ] Cortar netplay, VMU/save persistente, intro/créditos, modos extras,
  vozes e efeitos não usados na luta.
- [ ] Usar clock fixo, input por frame, screenshots e WAV do port Linux
  0.9.7 como oráculo de regressão.
- [ ] Carregar uma música por luta e poucos SFX; não mapear todo o sistema
  de som antes do MVP.

## Anti-atalhos (evitar)

- [ ] Não mexer no renderer sem cena determinística/A-B; seleção variável
  entre runs invalida a comparação.
- [ ] Não usar `MMD_FILE_NAME` como caminho principal sem testar MP3; o
  caminho com evidência no HLE até aqui é `MMD_BUFFER`.
- [ ] Não tratar `DPWWW/BGM.MID` como música de luta.
- [ ] Não confiar no heap de 64 MiB do HLE como se fosse o console.
- [ ] Não gastar tempo em mipmaps/fog/paletted antes de o palco/HUD
  aparecerem corretamente.
- [ ] Não portar AICA/driver de som completo antes de uma luta estável.
- [ ] Não copiar código do SA1 (licença upstream não declarada); copiar
  somente padrões e lições.
- [ ] Não chamar `GETUPTIMEMS()` no código decompilado do jogo (`.mod`, onde
  o stub retorna 0); usar no applet BREW quando necessário (M0 já o usa para
  medir o callback do timer).
- [ ] Não perder `.mod`/dados/overlays do mesmo build: A/B com artefatos
  misturados não vale.
