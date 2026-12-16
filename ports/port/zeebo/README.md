# Zeebo M0 — bring-up BREW oficial

Prova de plataforma; ainda não liga o jogo CvS2. Código novo usando as interfaces
da SDK oficial, sem linkar código de port de terceiros.

## Build

```sh
make -C ports/port/zeebo all
```

Defaults:

- SDK: `~/projects/zeebo_demoscene/vendor` (`VENDOR=...` para alterar).
- Saída: `~/cvs2_data/cvs2-m0-build/` (`OUT=...`).
- `arm-none-eabi-gcc` ARMv6 soft-float, linker script oficial `elf2mod.x`,
  `elf2mod.exe` via Wine, `AEEModGen.c`, `AEEAppGen.c`, e wrappers SDK
  `EGL_1x.c`, `GLES_1x.c`, `GLES_ext.c`.
- `.mif` de 60 bytes, ClassID `0x0BE07C52`.

M0 padrão mede EGL/clear, heap HLE, enumeração/poll de IHID e fallback `EVT_KEY`. O probe de áudio que exercita PAK→IFile→MMD_BUFFER→IMedia usa um PAK de dados do jogo:

```sh
: "${CVS2_DATA:?export CVS2_DATA to your CVS2 data workspace}"
make -C ports/port/zeebo audio-probe-midi-pak CVS2_DATA="$CVS2_DATA"
ln -f "$CVS2_DATA/cvs2-m1-pack/CVS2DISC.PAK" \
  "$CVS2_DATA/cvs2-audio-midi-pak-probe/CVS2DISC.PAK"
cd "$CVS2_DATA/cvs2-audio-midi-pak-probe"
ZEEBX_GPU=0 zeebx run cvs2z_audio_probe.mod --seconds=8 \
  --dump-audio=cvs2_audio_midi_pak.wav --serial=cvs2_audio_midi_pak.serial.log
```

Esse teste reproduziu `DPWWW/BGM.MID` (45.986 B) do PAK no HLE, 8 s, peak −6,1 dB. É prova de I/O PAK + media buffer, não da música de luta (`ADX_ST00.BIN`) nem do hardware.

Para o M1 padrão sem buffers do smoke GLES, use `mem16`; o teste de cores
fica isolado em `mem16-smoke`/`mem16-smoke-run` (saída em `mem16-smoke/`).
A separação tira `smoke_frame` (969.356 B de BSS) do módulo do jogo,
economizando 973.696 B no `.mod` (inclui também o código/dados do objeto).
Para testar a arena DC estática de 16 MiB:

```sh
make -C ports/port/zeebo mem16
ZEEBX_CONSOLE_GL=1 make -C ports/port/zeebo mem16-run \
  ZEEBX=~/projects/zeebx-emu-copytex/target/release/zeebx
```

Para comparar o M1 com o port Linux usando o mesmo clock UTC, passe `CVS2_CLOCK`
(em segundos Unix; por exemplo, `946684800` = 2000-01-01 00:00:00 UTC). O
Makefile cria uma pasta distinta `mem16-clock-<epoch>` para não misturar flags:

```sh
: "${CVS2_DATA:?export CVS2_DATA to your CVS2 data workspace}"
make -C ports/port/zeebo mem16 CVS2_CLOCK=946684800 CVS2_DATA="$CVS2_DATA"
ln -f "$CVS2_DATA/cvs2-m1-pack/CVS2DISC.PAK" \
  "$CVS2_DATA/cvs2-m0-build/mem16-clock-946684800/CVS2DISC.PAK"
make -C ports/port/zeebo mem16-run CVS2_CLOCK=946684800 CVS2_DATA="$CVS2_DATA"
```

Em build HLE, o log `cvs2z-rtc` confirma data, dia da semana e contagem Shinobi.
Sem `CVS2_CLOCK`, o shim usa `GETTIMESECONDS()` do BREW.

Para reproduzir input por frame no HLE, passe `CVS2_PRESS` ao build. Cada chave
P1 (`start`, direções, `b1`–`b6`) fica ativa por 5 frames lógicos; o modo de
script substitui IHID só nessa variante. O hash do script isola os objetos:

```sh
: "${CVS2_DATA:?export CVS2_DATA to your CVS2 data workspace}"
PRESS='100:start,120:b1'
TAG=$(printf '%s' "$PRESS" | sha256sum | cut -c1-8)
make -C ports/port/zeebo mem16 CVS2_CLOCK=946684800 CVS2_PRESS="$PRESS" CVS2_DATA="$CVS2_DATA"
ln -f "$CVS2_DATA/cvs2-m1-pack/CVS2DISC.PAK" \
  "$CVS2_DATA/cvs2-m0-build/mem16-clock-946684800-press-$TAG/CVS2DISC.PAK"
make -C ports/port/zeebo mem16-run CVS2_CLOCK=946684800 CVS2_PRESS="$PRESS" CVS2_DATA="$CVS2_DATA"
```

`make -C ports/port/zeebo test-frame-input` roda os testes do parser no host.

Para reproduzir o smoke de textura separado:

```sh
make -C ports/port/zeebo mem16-smoke-run
```

## Verificado

- `make -j4 all`: passou; `AEEMod_Load` está no offset 0; `tools/check_vfp.py`
  encontrou zero instruções VFP/coproc 10/11; MIF volta com o ClassID esperado.
- M0 padrão: `.mod` 46.348 B; `.mif` 60 B; `zeebx info` reconheceu cabeçalho BREW e entry.
- Execução padrão no zeebx, rasterizador CPU, 2 s: `AEEClsCreateInstance` e
  `EVT_APP_START` retornaram sucesso, EGL criou superfície 640×480 e apresentou
  60 frames. GL reportou `OpenGL ES-CM 1.1` no modo padrão do emulador.
- Modo console (`ZEEBX_CONSOLE_GL=1`), 2 s, dois B1 injetados: GL reportou
  `OpenGL ES 1.0-CM`, apresentou 60 clears, e o IHID virtual enumerou um joystick
  com 18 botões (VID `0x1eaa`, PID `0x0135`) e entregou 4 eventos (UID `0x106c40b`,
  press/release por cada B1). `EVT_KEY` também recebeu as duas teclas; o applet
  retornou 0. Captura full-frame em `cvs2z_m0.gl.bmp`.
- Variante com arena estática de 16 MiB: `.mod` 23.720.732 B (arena + `dc_brew.o`, RD/NL, GLES, ADXF/IFile e stubs restantes); `mem16-run`
  testou `HOST_RAM`/`RAM_ADRS` reais do upstream com `CVS2_RAM_BASE` apontando
  para a BSS relocável, rejeitou limites, leu sentinelas e passou o teste
  `HOST_RELOC` numérico e simbólico. `--defsym=cvs2z_defsym_probe=cvs2z_game_ram+0x20000`
  também resolveu para o offset de BSS no HLE. Em 2 s apresentou 59 clears e
  retornou 0; sem PAK no diretório de build, o probe de arquivo fica skipped.
  `tools/gen_host_brew.py` tem 11 testes; o modo default rejeita ponteiro de função
  numérico, e `--preserve-code-pointers` rebasa os 266 alvos SH-4 para a imagem na
  arena. A saída ARM real transformada compilou (`host_data.o`) e relinkou em
  `dc_brew.o` (3,69 MB). O objeto transformado agora é ligado e exercitado no HLE
  como descrito no gate M1 abaixo; o que resta é progresso até luta e validação física.
- `dc_image_pack` do próprio upstream gerou `~/cvs2_data/cvs2-m1-pack/CVS2DISC.PAK`
  diretamente de `cvs2_dc_ateam.chd`: 706 arquivos, 221.584 KB e verificação CRC
  de readback; SHA-256 `5b4893fb4f0bc40f3b915198d6e0f5b4330fea9d2582c0ff48bacd50f17a7ad3`.
- File probe em `~/cvs2_data/cvs2-m1-ifile-probe/`:
  o build mem16 não compila mais `dc_gd.c` (GDFS) nem `cvs2_brew_image.c`.
  `cvs2_ifile_brew.c` abre o PAK via `IFileMgr`/`IFile` e fornece handles diretos
  (`open/read/seek/size/close`); `cvs2_dc_ifile.c` implementa `dc_gd_open/read_file/stop`
  sobre essa camada. O `dc_board.c` upstream, sem alterações, chamou `dc_init`;
  `1ST_READ.BIN` foi lido em `HOST_RAM` (2.387.249 B, FNV `c8013fd9`), com
  leitura/seek diretos e comparação dos primeiros 4096 B. `cvs2_gdfs_ifile.c`
  fornece a ABI `gdFs*` que o decompilado ainda chama, toda sobre
  `cvs2_ifile_*`/IFile; o probe HLE passou `gdFsInit/Open/GetFileSize/Seek/Read/Close`
  e comparação dos mesmos 4096 B. O log BREW mostrou
  `IFileMgr::OpenFile`, `IFile::Read`, `IFile::Seek` e `IFile::Release`; zeebx
  retornou 0, 149 clears/5 s. Os stubs de libc/clock são exclusivos do probe;
  não executam o programa SH-4 nem validam `host_reloc`.
- M1: `dc_program.reloc` PASS (1.874 slots); o hook CMake usa a arena `cvs2z_game_ram`
  em `dc_game`/`cvs2_lib`/`cvs2_port`, preservando a base numérica do `gen_host.py`.
  ADXF lê os arquivos por IFile. O applet liga o RD/NL upstream e `cvs2_rd_gles.c`,
  traduz IHID → Maple/PDS e dirige `dc_program.main` pelo timer. No teste HLE
  pré-correção de pacing, `--keys=2500:start:200` entregou Start (UID 0x0106c402):
  sem input o aviso de cartão permaneceu; com Start, o fluxo seguiu por créditos/ADX
  até GroovePoint Ranking em 30 s (827 timers/30.032 ms virtuais, sem fault),
  `.mod` 23.720.732 B e 0 VFP. Esses tempos/tamanho são históricos, não o build atual.
- No-input HLE, também antes da correção de pacing: 5 s exercitaram o sort, com
  132 frames/RD_TRANS, 23.440 triângulos ordenados e pico de 180 por frame; aviso
  de cartão legível em fundo preto.
- Corrigi o split preto/laranja: o backend tratava os três vértices de `RD_FRAME.background`
  como um único triângulo, deixando o clear color à mostra na outra metade. Agora
  extrapola o quarto canto do plano e desenha o quad; clear preto no jogo e reset
  de cache EGL/NL/RD antes/depois do applet. O screenshot de aviso/credits agora
  cobre a tela toda. O backend ordena estavelmente `RD_TRANS` far-to-near pelo ponto
  médio de 1/w e faz PUNCH escrever depth. Faltam deep-triangle splitting, two-pass
  alpha e grupos 3D; a tela de ranking ainda tem artefatos e não há luta completa.
- `GETRAMFREE` no HLE padrão reporta ~64 MiB e `total=0`; não usar para concluir
  que o limite físico de 32 MiB foi atendido.
- Smoke do backend GLES (`cvs2_rd_gles.c` + `cvs2_gles_smoke.c`) no build
  opcional `mem16-smoke`: o backend percorre `RD_FRAME`/`RD_TRI`, aplica
  estado/blend/depth/alpha e desenha listas com `GL_FIXED`. Decodifica
  `RD_ARGB1555`, `RD_RGB565`, `RD_ARGB4444`, `RD_PAL4` e `RD_PAL8` para RGBA.
  A captura Zeebx 640×480 mostrou os dois quads de tela (ARGB1555 e PAL4) e
  o inset ARGB4444 com as cores previstas; chamadas GLES e 60 frames foram
  observados. O `mem16` padrão não liga `cvs2_gles_smoke.o`.
- Build M1 padrão sem smoke (22.880.236 B), com PAK hardlinked ao diretório
  do módulo, rodou 35 s no HLE antes da correção de pacing: `dc_init`/IFile
  passaram, Start foi recebido, 906 timers/907 swaps, retorno 0; o jogo chegou
  a solicitar `ADXT_StartFname` (stub fraco, portanto sem áudio de luta). É
  evidência histórica de progresso de boot, não prova de partida ou render visual
  correto.
- Build pós-fix, rota HLE por `--keys` de 215 s: entrou em combate Ryu vs.
  Rolento (`First Attack`), mas os sprites se sobrepõem no centro; palco 3D preto,
  seam vertical. Captura em `$CVS2_DATA/cvs2-m0-pacing-profile-215s.bmp`; serial em
  `$CVS2_DATA/cvs2-m0-pacing-profile/mem16-clock-946684800/pacing-profile-215.serial.log`.
  Na janela de luta `waits=4410`, `avg_period_us=242260` e `work_ms=16913`, dos
  quais `rd_submit_ms=14439`, `game_ms=1915`, `swap_ms=559`. Isso é HLE e mede
  submissão CPU, não tempo exclusivo de GPU; a fase explica o overrun do timer.
- O sort básico far-to-near de `RD_TRANS` foi ligado; ainda faltam
  deep-triangle splitting/two-pass alpha, caminho nativo 16-bit/paletted,
  offset, fog e mips.

## Não verificado / próximo

- Nenhum teste em Zeebo físico. Aceitação do pacote/loader e heap real são gates
  separados; usar somente o método homebrew já autorizado no console.
- IHID direto foi exercitado no HLE; a enumeração encontrou joystick virtual e
  os eventos foram lidos. Ainda não há Z-Pad/hardware físico para validar UIDs.
- O zeebx retorna `EFAILED` quando a fila IHID está vazia, apesar de a documentação
  do SDK dizer `AEE_ENOMORE`; o poll aceita ambos sem log repetido.
- Timer M1: o rearm agora é start-to-start (`GETUPTIMEMS` do applet desconta o
  trabalho do callback), mantendo o pedido de 28 ms. No HLE, 70 timers/70 game
  waits por janela, período médio 28.000–28.028 µs; o teste de 10,016 s fez
  355 timers/356 swaps. Não é cadência física; o guia recomenda ~35 FPS exibidos,
  e separar essa apresentação da lógica DC (~59,94 Hz) segue aberto.
- O emulador reporta a classe não suportada `0x0106e415` durante teardown, mas
  o applet termina normalmente. Não tratar como evidência de falha física.
- Próxima prova física: Z-Pad/HID, heap/maior bloco e relação da base BREW com
  `CVS2_RAM_BASE`/`HOST_RAM` antes de integrar a decompilação. A arena `.bss`
  estática é uma hipótese de mapa, ainda sem validação no aparelho.
