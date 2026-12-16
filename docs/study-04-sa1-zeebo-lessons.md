# Estudo: o port SA1→Zeebo como inspiração para o CvS2

Fontes lidas (somente leitura; nada alterado em `~/projects/sonic-adventure-zeebo`):
`ports/zeebo/{Makefile,app.c,check.sh,zaudio.c,platform/brew_egl.c}`,
`ports/zeebo/tools/{build.sh,novfp.sh,adx2media.py,sfx_render.cpp}`,
`ports/zeebo/docs/{zeebo-port-plan.md,roadmap-ate-o-titulo.md,debito-tecnico-2026-11-25.md,checklist-teste-zeebo-fisico.md,otimizacoes-propostas.md}`,
e a skill local `sonic-adventure-zeebo-port`.

Licença: o decomp do SA1 não declara licença upstream. Usar apenas padrões,
números e lições; não copiar código para o CvS2. O decomp do CvS2 é AGPL-3.0.

## 1. O que o SA1 já resolveu que o CvS2 ainda vai enfrentar

O SA1 é um port maior e mais maduro, mas os problemas são os mesmos:
timer/pacing, áudio sem AICA, orçamento de 32 MB, upload de textura,
ordenação 2D/3D, profiling em ARM11 sem VFP e validação no console físico.
As soluções abaixo são padrões, não receitas para copiar.

### 1.1 Timer e pacing: correção aplicada no CvS2, meta ainda aberta

O `m0.c` do CvS2 originalmente chamava `m0_schedule()` no fim do callback e
somava trabalho + 28 ms. P0-2 agora captura `GETUPTIMEMS()` no início e rearma
no fim com o atraso restante (`max(1, 28 ms - trabalho)`), preservando um
período start-to-start de 28 ms sem alterar a lógica do jogo. A cada 70 callbacks,
o log `cvs2z-pacing` registra timers, swaps, `game_probe_frame_count()`,
elapsed_ms, período médio medido e alvo.

Medição no zeebx HLE, clock/input fixos: cinco janelas de 70 timers registraram
70 game waits cada e média de 28.000–28.028 µs; o run de 10,016 s virtuais fez
355 callbacks e 356 swaps. O baseline com rearm no fim apresentou 253 swaps em
10,010 s. A taxa melhorou no HLE; nada disso mede o Zeebo físico.

A observação confirma um wait lógico por callback no teste M1, mas não decide a
arquitetura de ritmo: o CvS2 DC é ~59,94 Hz, enquanto o Developer Guide recomenda
até 35 FPS exibidos para evitar flicker. O timer continua em 28 ms (~35,7 Hz
nominais); não declarei 60 FPS nem implementei acumulador 16/17 ms ou split de
lógica/apresentação. Isso exige resolver o contrato e medir no console.

No run pós-fix de 215 s, o HLE chegou à luta Ryu vs. Rolento, mas os lutadores
ficaram sobrepostos no centro e o stage permaneceu preto, com seam vertical.
O perfil da janela de luta em `waits=4410` mediu `avg_period_us=242260` e
`work_ms=16913`, repartidos em `game_ms=1915`, `rd_submit_ms=14439` e
`swap_ms=559`. Assim, o tempo dentro de `cvs2_rd_gles_draw_frame` domina esse
HLE; é custo CPU/submissão, não tempo exclusivo de GPU. O log RD também tem
`origin scene=3304`, `front=230`, `badtex=0`, `badstate=0`, mas isso não prova
que a geometria do stage foi submetida/renderizada. Falta comparar uma luta
fixa Linux/HLE e investigar a lista/transformação do stage.

O padrão do SA1 foi reaproveitado como princípio (armar o próximo timer contando
o trabalho já gasto), não como código. Se o ritmo-alvo passar a 60 Hz lógico,
o acumulador de fração 16/17 ms do SA1 é uma referência, mas não o aplique até
separar lógica de apresentação e reconciliar o limite do guia.

### 1.2 Áudio: o SA1 já tem o caminho MP3 + IMA que o CvS2 precisa

O SA1 abandonou o AICA em tempo real e resolveu o áudio em duas categorias:

- **música e áudio longo**: ADX convertido no host para MP3 128k estéreo;
  quando o ADX tem laço, gera `nome.mp3` (faixa inteira) e `nome_lp.mp3`
  (só o trecho de laço). O DSP do BREW decodifica MP3; o ARM não paga
  decodificação. O laço é encadeado no `MM_STATUS_DONE` (primeiro o arquivo
  inteiro, depois o `_lp` em repeat).
- **vozes e efeitos curtos**: IMA ADPCM em `.wav`, mono, 22.050 Hz, em
  memória/buffer. Pool limitado a 2 IMedia de efeitos para caber no limite
  de 4 objetos codificados simultâneos do DSP (música + voz + 2 SFX).
- **SFX de MLT/SMLT**: `sfx_render.cpp` renderiza os bancos no host com o
  backend de som do decomp (o mesmo papel do MASARU.DRV no AICA) e grava
  clips IMA ADPCM com introdução + trecho de laço separado. O jogo chama
  `sdMidi*`/MIDI e o port intercepta e toca os clips.

O SA1 também documentou os tropeços:
- stream PCM próprio via `IMediaPCM` + `ISource` funciona, mas o zeebx segura
  só ~0,5 s e entrega backlog acima do tempo real quando o jogo trava; usar
  mídia nativa do DSP (arquivo/buffer), não stream caseiro;
- `--dump-audio` do zeebx às vezes só captura depois dos primeiros quadros;
  abrir mídia tarde e validar por correlação com o WAV/decodificação, não
  por `IMedia::Play` no log;
- o limite de 4 objetos codificados é real; música MP3 usa o único decoder
  de MP3 (conforme o guia).

Aplicação direta no CvS2:
- a música de luta é `ADX_ST00.BIN` (stream 537, `song_tbl[0]`), não
  `DPWWW/BGM.MID`;
- converter `ADX_STxx.BIN` para MP3 (com `_lp.mp3` se o header ADX tiver
  laço) e tocar por `IMedia` arquivo/MP3, como o SA1 faz;
- converter vozes/curtos para IMA WAV em buffer, respeitando o pool de no
  máximo 4 objetos;
- para SFX de `DPETC/DP2SOUND.MLT` (SMLT), seguir a ideia do `sfx_render`:
  renderizar no host com o backend de som do CvS2 (`snd_nl`/`snd_drv` ou
  equivalente PC) e tocar clips IMA, sem portar AICA para o ARM;
- primeiro gate de leitura de áudio real do pacote já passou: `audio-probe-midi-pak`
  leu `DPWWW/BGM.MID` do PAK via PAK/IFile e tocou por `MMD_BUFFER` no HLE
  (8 s, peak −6,1 dB). Isso valida o adaptador/decoder MIDI, não BGM de luta.
  Próximo passo é testar MP3 por arquivo com `ADX_ST00.BIN` convertido e
  depois IMA para SFX/curtos;
- validar o caminho de arquivo do zeebx com MP3 antes de concluir que
  `MMD_FILE_NAME` é inútil: o SA1 define `ZMM_FILE_NAME 0` (mesmo valor
  numérico de `MMD_FILE_NAME` no header do SDK) e toca MP3 por arquivo no
  zeebx; o probe do CvS2 que ficou mudo usou WAV PCM/IMA por arquivo e pode
  ser uma diferença de formato/caminho do HLE, não uma regra geral;
- não gastar tempo com QAudioFX/reverb/Doppler: o guia diz que não está no
  primeiro firmware.

### 1.3 Renderer: estado GL, textura e ordem 2D/3D

O SA1 mediu antes de otimizar e achou três classes de ganho:

- **Espelho de estado GL**: cache de blend, depth mask, textura 2D, modo de
  matriz, projeção e ponteiros reduziu ~1,9 milhão de chamadas GL em 100 s
  de run, com imagem idêntica. O CvS2 hoje chama `glBindTexture`,
  `glTexParameterx` (4×), `glVertexPointer`/`Color`/`TexCoord` e
  `glDrawArrays` por triângulo. Um cache de estado por frame e um
  agrupamento por estado/textura é o quick win mais óbvio de CPU/driver.
- **Texturas**: o SA1 tem `TEX16=1` para subir 565/5551/4444 direto, sem
  converter tudo para RGBA8888; e `alpha_bleed` (3 passes) para texels
  transparentes com RGB lixo não vazarem em `GL_LINEAR`. O CvS2 ainda
  converte tudo para RGBA8888 e usa cache fixo de 32 texturas (risco de
  memória). Copiar a ideia: formato nativo quando a fonte já é 16 bits,
  alpha bleed para cutout, cache com teto em bytes.
- **Mips**: implementar cadeia completa `0..q` até 1×1 com o mesmo
  internal format; não usar `SGIS_generate_mipmap` (o guia diz que não há).
- **Ordem 2D/3D**: o SA1 aprendeu a não usar um ortho global nem depth
  global; o estado é escopado por origem (`RD_SCENE`/`RD_FRONT`/`RD_SPRITE`
  no CvS2 já é um começo) e cada passe tem seu depth/blend. Provar mudanças
  com A/B de HUD, pausa e preview, não só com a cena 3D.
- **Diagnóstico de textura branca/preta**: no SA1, retângulos brancos não
  eram o decoder; era um campo de tamanho 0 no shim de carregamento. No
  CvS2, o probe de textura já mostrou centroides não pretos na CPU mas saída
  GL preta: a lição é isolar o caminho de upload/UV/estado com um quad e
  comparar formato/mean RGBA com o decode do host, antes de culpar o
  decoder ou o asset.

### 1.4 Memória: overlays e orçamento de 32 MB

O SA1 chegou a 24 MB de `.mod` + 249 `.ovl`, e a métrica que importa é
**RAM de pico = `.mod` + malloc**, não o tamanho do arquivo no disco. Para
caber, usa:

- applet residente pequeno; código e dados de cada área/fase em overlays;
- `IMemCache1` (`CLSID 0x0106e415`) para flush de I-cache após carregar
  código overlay;
- `NOLOAD`/mapa de arena por trechos, com cuidado com ponteiros
  one-past-end (`WORK_AREA_END`);
- pastas `keep_build` que preservam `.mod` + `.ovl` do mesmo build, porque
  misturar versões quebra longe da causa.

O CvS2 M1 padrão sem teste de smoke está em 22.880.236 B (`.mod`, 20.585.832 B
`.bss`: 16 MiB de arena + 3.808.616 B fora dela); contra o teto documentado de
32 MiB, a margem teórica é 10.674.196 B (10,18 MiB), ainda sem medir heap físico.
O alvo de diagnóstico `mem16-smoke` adiciona o `smoke_frame` de 0xeca8c B e mede
23.853.932 B; isolá-lo do build padrão economiza 973.696 B de módulo
(969.356 B de BSS do frame mais código/dados do objeto). `first_frame` em
`rd.c` permanece porque é o `RD_FRAME` real do jogo.

### 1.5 Ferramentas de build e validação

O SA1 tem um pipeline que o CvS2 pode copiar em escala menor:

- `build.sh` com `flock` (duas sessões não corrompem `build/`), `LC_ALL=C`
  para build reprodutível, carimbo de flags em `.flags` e manifest com
  SHA-256 do que foi instalado;
- `novfp.sh`: falha se qualquer instrução VFP/coproc 10/11 aparecer;
  obrigatório no Zeebo ARM1136J-S;
- `check.sh`: applet, selftest, `SwapBuffers`/texturas no zeebx, input muda
  o frame, além de gates opcionais de jogo;
- `hash_ref.sh`/`hash_gate.sh`: hash determinístico do que chega ao GL
  (vértices, estado, textura) por quadro; mudança de timing não deve ser
  confundida com mudança de desenho; regenerar referência só quando a
  mudança visual é intencional;
- `keep_build.sh`: preserva `.mod` + dados dependentes para A/B;
- matriz de fases/chefes via `DEBUG_TITLE` + `stage_matrix.sh`, e um menu
  de debug que entra direto numa fase.

Para o CvS2, o equivalente mais valioso é um `check.sh` curto com:
`AEEMod_Load` offset 0, zero VFP, 11 testes do `gen_host_brew.py`, um frame
determinístico (clock fixo + input por frame) e log de heap/RAM. E um
`CVS2_DEBUG_FIGHT` (estágio/personagens) para entrar direto na luta, sem
navegar 195 s de menus e sem seleção aleatória.

### 1.6 Telemetria e checklist físico

O SA1 mede a cada ~2 s:

- `tperf`: ms por quadro, distribuição por número de vsyncs, % jogo/GL/swap;
- `vprof`: ms de jogo por quadro, GL, swap, quadros, janela;
- `mem`: livre, mínimo livre, maior bloco (via `GETRAMFREE`);
- `tfun`: uptime, janela, período médio pedido, tiques na janela;
- `ttex`: texturas vivas, KB nominais RGBA e 16bpp, uploads por formato.

O CvS2 hoje só imprime frame, keys, HID events e heap a cada 35 quadros.
Adicionar esses contadores é barato e resolve três dúvidas atuais: se o
timer está a 60 Hz, se o custo está no jogo ou no GL, e se o heap físico
está perto do limite.

O checklist físico do SA1 é o modelo para o CvS2:
- registrar build/hash exato e layout instalado;
- `GETRAMFREE` no boot, título, luta, troca de personagem/estágio e retorno
  ao menu, com mínimo livre e maior bloco;
- áudio: BGM com laço, SFX, voz, simultaneidade, `IMedia::Play` + captura
  de áudio (não confiar em log de chamada);
- controles: Z-Pad, dois controles, holds longos, analog;
- GLES: extensões usadas, watchdog, `IMemCache1` se houver overlay;
- evidência: hash do `.mod`, fluxo de teclas, tempo, captura e log.

### 1.7 Performance ARM11 sem VFP: medir o jogo antes do renderer

O SA1 mediu que ~88% do quadro era código do jogo ARM, ~9% submissão GL e
~2% swap; 63,7% das amostras eram soft-float. O CvS2 também compila o jogo
com `-mfloat-abi=soft` e ainda não tem nenhum perfil de instruções. Antes de
otimizar o backend GLES ou tentar dynamic resolution, medir:
- `zeebx --profile` / sampled PC para ver se o tempo está no jogo
  (soft-float, nl math, colisão) ou no desenho;
- histograma de chamadas GL do guest (o zeebx imprime no fim do run);
- contagem de instruções por frame;
- só então decidir entre cache de estado GL, `-O2` em arquivos quentes,
  matemática inteira/fixed ou dynres.

O SA1 também mostra que `dynamic resolution` via
`eglSetSurfaceScaleQUALCOMM` existe, mas só ajuda o custo de fill (a GPU,
~9% no SA1), não o jogo; manter em 0 até medir.

## 2. O que fazer no CvS2, em ordem de inspiração

1. **Pacing e telemetria primeiro**: corrigir o agendador para período
   medido do início do tique, acumulador 16/17 ms, e logar jogo/GL/swap/
   RAM/Hz. Confirmar se o jogo espera 1 ou 2 `nlWaitVSync` por frame.
2. **Áudio pelo caminho do SA1**: `ADX_ST00.BIN` → MP3 com laço via
   `adx2media` (ou equivalente CvS2), curtas/vozes em IMA WAV buffer,
   SFX de MLT renderizados no host; pool de 4 IMedia; validar com WAV
   capturado e correlação, não com retorno 0.
3. **Renderer mais barato e mais correto**: cache de estado GL e batching
   por estado/textura; TEX16/alpha bleed/cache limitado por bytes; um quad
   de referência para isolar UV/textura; depois o caminho de perspectiva.
4. **Cena determinística**: clock/RTC fixo, input por frame, `CVS2_DEBUG_FIGHT`
   e uma referência Linux (já existe `CVS2_CLOCK`/`CVS2_PRESS`/`CVS2_SHOT`/
   `CVS2_WAV` no port 0.9.7).
5. **Memória**: medir heap físico; remover buffers de debug; só então
   considerar overlays no estilo SA1.
6. **Gates**: `check.sh` compacto com VFP, testes host, frame hash e
   checklist físico.

## 3. O que NÃO copiar do SA1

- não copiar código (licença do SA1 não declarada); copiar o padrão e
  reescrever no estilo do CvS2;
- não copiar o escopo gigante de overlays/76 fases antes de o CvS2 ter
  uma única luta estável;
- não copiar o `IMediaPCM`+`ISource` de stream contínuo; usar mídia nativa
  do DSP (MP3/arquivo e IMA/buffer);
- não usar um ortho/depth global para cenas 2D+3D; escopar por origem;
- não confiar em hash do último frame quando o timing muda; comparar
  imagens/estado do mesmo frame lógico;
- não usar `GETUPTIMEMS()` para pacing no `.mod` (retorna 0); usar timer
  próprio no applet (`GETTIMESECONDS`/contador), como o SA1 fez.

## Referências locais do SA1

- `~/projects/sonic-adventure-zeebo/ports/zeebo/Makefile` (flags, HOTOPT,
  DYNRES, TEX16, AUDIO)
- `~/projects/sonic-adventure-zeebo/ports/zeebo/app.c` (timer acumulador,
  `next_delay`, vprof/tfun)
- `~/projects/sonic-adventure-zeebo/ports/zeebo/zaudio.c` (MP3/IMA/4 IMedia)
- `~/projects/sonic-adventure-zeebo/ports/zeebo/tools/adx2media.py`
- `~/projects/sonic-adventure-zeebo/ports/zeebo/tools/sfx_render.cpp`
- `~/projects/sonic-adventure-zeebo/ports/zeebo/check.sh`
- `~/projects/sonic-adventure-zeebo/ports/zeebo/tools/build.sh`
- `~/projects/sonic-adventure-zeebo/ports/zeebo/docs/checklist-teste-zeebo-fisico.md`
- `~/projects/sonic-adventure-zeebo/ports/zeebo/docs/otimizacoes-propostas.md`
