# Zeebo M0 — bring-up BREW oficial

Prova de plataforma; ainda não liga o jogo CvS2. Código novo usando as interfaces
da SDK oficial, sem linkar código de port de terceiros.

## Build

```sh
make -C ports/port/zeebo all
```

Defaults:

- SDK: `~/projects/zeebo_demoscene/vendor` (`VENDOR=...` para alterar).
- Saída: `/media/rafaelfrequiao/SSD500/cvs2_data/cvs2-m0-build/` (`OUT=...`).
- `arm-none-eabi-gcc` ARMv6 soft-float, linker script oficial `elf2mod.x`,
  `elf2mod.exe` via Wine, `AEEModGen.c`, `AEEAppGen.c`, e wrappers SDK
  `EGL_1x.c`, `GLES_1x.c`, `GLES_ext.c`.
- `.mif` de 60 bytes, ClassID `0x0BE07C52`.

M0 padrão mede EGL/clear, heap HLE, enumeração/poll de IHID e fallback `EVT_KEY`. Para testar a arena DC
estática de 16 MiB:

```sh
make -C ports/port/zeebo mem16
ZEEBX_CONSOLE_GL=1 make -C ports/port/zeebo mem16-run \
  ZEEBX=/home/rafaelfrequiao/projects/zeebx-emu-copytex/target/release/zeebx
```

## Verificado

- `make -j4 all`: passou; `AEEMod_Load` está no offset 0; `tools/check_vfp.py`
  encontrou zero instruções VFP/coproc 10/11; MIF volta com o ClassID esperado.
- M0 padrão: `.mod` 45.484 B; `.mif` 60 B; `zeebx info` reconheceu cabeçalho BREW e entry.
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
- `dc_image_pack` do próprio upstream gerou `/media/rafaelfrequiao/SSD500/cvs2_data/cvs2-m1-pack/CVS2DISC.PAK`
  diretamente de `cvs2_dc_ateam.chd`: 706 arquivos, 221.584 KB e verificação CRC
  de readback; SHA-256 `5b4893fb4f0bc40f3b915198d6e0f5b4330fea9d2582c0ff48bacd50f17a7ad3`.
- File probe em `/media/rafaelfrequiao/SSD500/cvs2_data/cvs2-m1-ifile-probe/`:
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
  traduz IHID → Maple/PDS e dirige `dc_program.main` pelo timer. `--keys=2500:start:200`
  entrega `Start` (UID 0x0106c402): sem input o aviso de cartão permanece; com Start
  a sequência segue por créditos/ADX até GroovePoint Ranking aos 30 s. 827 timers,
  30.032 ms virtuais, sem fault; `.mod` 23.720.732 B, 0 VFP.
- HLE no-input de 5 s exercitou o sort: 132 frames com RD_TRANS, 23.440 triângulos
  ordenados no total, pico de 180 por frame; aviso de cartão legível em fundo preto.
- Corrigi o split preto/laranja: o backend tratava os três vértices de `RD_FRAME.background`
  como um único triângulo, deixando o clear color à mostra na outra metade. Agora
  extrapola o quarto canto do plano e desenha o quad; clear preto no jogo e reset
  de cache EGL/NL/RD antes/depois do applet. O screenshot de aviso/credits agora
  cobre a tela toda. O backend ordena estavelmente `RD_TRANS` far-to-near pelo ponto
  médio de 1/w e faz PUNCH escrever depth. Faltam deep-triangle splitting, two-pass
  alpha e grupos 3D; a tela de ranking ainda tem artefatos e não há luta completa.
- `GETRAMFREE` no HLE padrão reporta ~64 MiB e `total=0`; não usar para concluir
  que o limite físico de 32 MiB foi atendido.
- Smoke do backend GLES (`cvs2_rd_gles.c` + `cvs2_gles_smoke.c`) no mem16:
  o backend percorre `RD_FRAME`/`RD_TRI`, aplica estado/blend/depth/alpha e desenha
  listas com `glVertexPointer`/`glColorPointer`/`glDrawArrays` em `GL_FIXED`.
  Também decodifica na CPU os formatos `RD_ARGB1555`, `RD_RGB565`, `RD_ARGB4444`,
  `RD_PAL4` e `RD_PAL8` para `GL_RGBA`/`GL_UNSIGNED_BYTE`. No zeebx com
  `ZEEBX_CONSOLE_GL=1`, o smoke com dois quads (ARGB1555 vermelho/verde sobre
  azul/branco; PAL4 amarelo/ciano sobre magenta/preto) deu as oito cores esperadas
  em BMP e `.gl.bmp` (640×480). O sort básico far-to-near de `RD_TRANS` foi ligado;
  ainda faltam deep-triangle splitting/two-pass alpha, caminho nativo 16-bit/paletted,
  offset, fog e mips.

## Não verificado / próximo

- Nenhum teste em Zeebo físico. Aceitação do pacote/loader e heap real são gates
  separados; usar somente o método homebrew já autorizado no console.
- IHID direto foi exercitado no HLE; a enumeração encontrou joystick virtual e
  os eventos foram lidos. Ainda não há Z-Pad/hardware físico para validar UIDs.
- O zeebx retorna `EFAILED` quando a fila IHID está vazia, apesar de a documentação
  do SDK dizer `AEE_ENOMORE`; o poll aceita ambos sem log repetido.
- Timer: 28 ms pedido; o HLE apresentou aproximadamente 30 frames/s. Isso não é
  medida de cadência física.
- O emulador reporta a classe não suportada `0x0106e415` durante teardown, mas
  o applet termina normalmente. Não tratar como evidência de falha física.
- Próxima prova física: Z-Pad/HID, heap/maior bloco e relação da base BREW com
  `CVS2_RAM_BASE`/`HOST_RAM` antes de integrar a decompilação. A arena `.bss`
  estática é uma hipótese de mapa, ainda sem validação no aparelho.
