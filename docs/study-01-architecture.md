# Estudo 01 — arquitetura do upstream e molde do port Zeebo

Branch criada: `zeebo-port` neste repositório (a partir da
`main`, commit `6a1b6c2`). O checkout deste repositório é a decomp + ports existentes;
notas e plano ficam aqui em `docs/`.

## 1. O que já existe no upstream

Programas C decompilados (byte-matching): `src/` (arcade), `src/test/` (test
program), `src/dc/` (Dreamcast) → 4 programas linkados num executável:
`arc_program`, `us_program`, `test_program`, `dc_program` (`naomi_host.h`).

Camada `ports/port/`:

| Parte | Arquivos | Papel |
|---|---|---|
| `naomi/` | `naomi_board.c` (823), `naomi_gd.c` (880), `naomi_state.c` (2717), `nl_am.c`, `naomi_zip.c` | placa NAOMI: RAM em `NAOMI_RAM_BASE`, boot, VRAM/DMA, ROM GD, EEPROM/backup, save state p/ rollback |
| `nl/` | `nl_tex.c` (1329), `nl_obj.c` (1571), `nl_xmtr.c` (592), `nl_lz.c`, `nl_strip.c`, `nl_sprite.c`, `nl_math.c`/`nl_matha.c` | libnaomi (câmera, matrizes, texturas, strips, sprites) — gera a cena |
| `dc/` | `dc_image.c`, `dc_gd.c`, `dc_vcdiff.c`, `dc_eng.c`, `dc_adx.c`, `dc_vmu.c`, `dc_board.c` | Dreamcast: leitura de disco (CHD/GDI/CUE/ISO), patch EN, ADX, VMU |
| `render/` | `rd.c` (516), `rd.h`, `rd_list.h`, `rd_gl1.c` (3642), `rd_gl1_tex.c` (416), `rd_gl1_tex.c`, `rd_soft.c` (2663), `rd_gpu.c` (SDL_GPU) | abstração de render: listas de triângulos e estados |
| `snd/` | `aica.c` (2146), `snd_drv.c` (3181), `arm7.c` (1466), `arm7_jit*.c`, `s3l.c` | som: AICA, driver do sound CPU em C (3DS/PSP), interpretador/JIT ARM7 |
| `sys/` | `coro_arm.c`, `coro_psp.c`, `coro_i386.c`, `divzero_*.c`, `restart.c`, `gamez_*.c` | corrotina p/ `main()` do jogo, divisão por zero = 0, restart |
| frentes | `sdl/` (main_sdl.c 2323), `ctr/` (main_3ds.c 1675 + ctr_render.c 9060), `psp/` (main_psp.c 1450 + psp_render.c 3167), `mister/` | janela/entrada/áudio/leitura de disco/tempo e backend de render |
| testes | `tests/` do port, `tools/hostdiff.py`, `rd_frame_file.c` | comparação de quadros/render |

### Fluxo de um quadro

1. Frente chama `naomi_run_frame()` (corrotina `coro_arm.c`) → jogo roda até
   esperar o próximo vertical blank. O jogo (C) chama libnaomi → `nl_*` →
   `rd_strip()`/`rd_quad()`/`rd_gpu_*`, que empilham `RD_TRI` (três `RD_VTX`
   com x,y em pixels, z = 1/w, u,v, base/offset ARGB + estado) em 3 listas
   (`RD_OPAQUE`, `RD_PUNCH`, `RD_TRANS`) num pool (`RD_FRAME`, `rd_list.h`).
2. `host_present()` (da frente) desenha:
   - soft: `rd_end_frame(frame, RD_WIDTH)` rasteriza em RGB(A) 640×480;
   - GL1: `rd_gl1` desenha as listas via GL fixed-function;
   - GPU: `rd_gpu_*` (3DS/PSP/MiSTer usam backends próprios; 3DS usa `rd_gpu_tl`
     para transformar modelos no hardware).
3. `rd_begin_frame()` zera as listas para o próximo quadro.

### Convenções do `rd.h`

- `RD_WIDTH/HEIGHT` = 640×480 (bate 1:1 com o framebuffer do Zeebo).
- Coordenadas já em pixels de tela; `z = 1/w` (maior é mais perto); **não há
  matriz de câmera para o backend** — a transformação foi feita no código do
  jogo (SH-4). O backend só projeta x,y em janela e usa z como profundidade.
- `RD_STATE`: blending (src/dst), depth (enum 8 valores), zwrite, alpha test,
  bilinear, offset de cor (add), fog, wrap clamp/flip, cull, `tex` (ponteiro
  `RD_TEXTURE`: w,h,format 1555/565/4444/PAL4/PAL8, texels já des-twiddled,
  mips, `serial`).
- `RD_SHARED_POOL`: em 3DS/PSP (`#if defined(__3DS__) || defined(__PSP__)`) o
  pool de triângulos é compartilhado e menor (`RD_POOL_TRIS` 7168/8192), porque
  o heap é curto. Sem isso, `RD_MAX_TRIS=32768` por lista ≈ 8+ MB. **No Zeebo
  teremos que ativar o pool compartilhado** (ex.: `CVS2_ZEEBO`/`__ZEEBO__`).

## 2. O que uma frente Zeebo precisa fornecer

Da `naomi_host.h` (interface da frente): `host_present`, `host_log`,
`host_time_us`/`host_clock_us`, `host_save_file`, `host_restart*`,
`host_read_start/busy/end` ou `host_ahead_*` (leitura assíncrona do disco),
`host_input` (`naomi_input.h`), `host_english`, além de implementar/ligar o
`naomi_board` e o `dc_*` (o PSP/3DS usam os mesmos módulos portáveis).

Pontos concretos:

- **RAM do jogo**: 3DS/PSP mapeiam a RAM principal em `CVS2_RAM_BASE` antes do
  heap (PSP: `0x0A000000`, `CVS2_RAM_SIZE=0x01000000` = 16 MB, só Dreamcast;
  a versão arcade precisa de 32 MB). No Zeebo não há `mmap` POSIX; ver se o
  loader do BREW aceita BSS/área de 16 MB num `.mod` ou se a RAM do jogo vira
  `MALLOC` no heap BREW e `CVS2_RAM_BASE` é escolhido dentro do heap (o
  `naomi_map_ram()` é o gancho; ver `naomi_board.c` e `psp_mem.c`/`ctr_alloc.c`).
  O heap BREW é ≤ 32 MB e **inclui o `.mod`** — 16 MB de RAM + código + cache
  de disco/texturas é o aperto central (igual ao PSP, que tem ~32 MB livres).
- **Render**: backend novo sobre **GLES 1.0-CM** (console real: `AEEIID_GLES11`
  NULL). `rd_gl1.c` é o modelo mais próximo (fixed-function, sem shaders):
  - usar variantes `x` (`GL_FIXED`) — não `glTexParameteri`/`glTexEnvi` do
    wrapper 1.1 (não existem no console);
  - texturas: `OES_compressed_paletted_texture` cobre PAL4/PAL8; RGBA/565/4444
    direto (sem FBO/mipmap automático; mips são `RD_TEXTURE.mip[]` já prontos);
  - blending/depth/alpha test equivalents (16-bit depth, **0 stencil**);
    `GL_COMBINE`/`ATI_imageon_misc`/`OES_draw_texture` disponíveis;
  - conferir se `rd_gl1.c` usa algo só de GL1 desktop (glTexEnvi, paletted
    EXT, rect textures) e portar para o subconjunto GLES 1.0 + extensões.
  - alternativa de bancada: `rd_soft.c` (CPU) — mas é cheio de float e
    per-pixel; no ARM11 soft-float deve ser lento demais para 60 fps; serve
    como renderer de conferência em zeebx/PC, não como alvo.
- **Áudio**: `snd_drv.c` + `aica.c` já rodam o driver AICA em C (3DS/PSP) e
  geram PCM; falta o backend de saída no BREW (IMediaPCM/ISource ou ISound).
  Limites: 4 objetos codificados simultâneos no DSP (SA1), `IMediaPCM` no
  zeebx segura só ~0.5 s de stream (lição do SA1 em `zmix.c`) — testar em
  zeebx antes de assumir; pode ser preciso o pool de `IMedia` do SA1.
- **Entrada**: IHID. Z-Pad = D-pad + 4 face + ZL/ZR (6 botões, mapeia
  LP/MP/HP + LK/MK/HK) + Start/Select; UIDs trocados do header (Button_1/2)
  conforme medido no SA1; USB HID para fightstick (mesmo caminho `zhid.c`).
- **Arquivos**: `IFileMgr`/`IFile` sobre NAND/SD. O CHD ATEAM medido tem
  188.072.633 B; a árvore já extraída pelo port Linux contém 706 arquivos de
  dados (226.902.473 B), mais o CHD. Os 635 anteriores eram entradas do nível
  raiz, não o total recursivo. Inventário/formats em `docs/assets-analysis.md`;
  runtime deve usar PAK/stream e buffers limitados, nunca carregar o disco todo;
  saves em `udata/` ≤ 64 KB; `cvs2.cfg` idem.
- **Tempo/laço**: `ISHELL_SetTimer` com acumulador de fração (16,17,17… ms a
  60 Hz; SA1 já faz `sa1z_frame_ms`), `host_present` no tique; sem
  `GETUPTIMEMS` no `.mod` (usar contador próprio/timer BREW).
- **Pilha**: default 32 KB do applet; o jogo do SA1 roda numa corrotina com
  pilha no heap (128 KiB; pico 19 KB). O CvS2 provavelmente precisa do mesmo
  (corrotina `coro_arm.c` já existe).

## 3. Risco #1: soft-float no ARM11

O Zeebo usa ARM1136J-S (a variante `J-S`, não `JF-S` com VFP); o target
compila `-mfloat-abi=soft`, e `novfp.sh` verifica zero instruções VFP. O
Developer Guide §7.3 alerta que plataformas ARM podem emular operações float
em software com custo elevado. O relato de que “VFP derruba o watchdog” não tem
log primário anexado; tratá-lo como não verificado. O CvS2 é um jogo de 2001
escrito em C com `Float`/`float` por toda parte (posições de sprites, `rd.h`,
`nl_matha.c` `nlAtan256`, `nl_obj.c`, `nl_xmtr.c`), e o 3DS roda isso com VFP
(268–804 MHz). No Zeebo cada operação float pode virar chamada libgcc (`__addsf3`…).
O SA1 mediu 52–59% das instruções em soft-float antes de otimizar (inteiro,
tabelas, `GL_FIXED`, T&L de hardware). Estratégia:

1. medir em zeebx cedo (contagem de instruções e perfil por função, com o
   binário `zeebx` já usado no SA1);
2. identificar as funções quentes (`rd.c`, `nl_obj.c`, `nl_tex.c`, `nl_math`,
   código do jogo) e trocar por inteiro/fixed-point ou LUTs quando o resultado
   for bit-idêntico (validar com `hostdiff`/testes no PC);
3. usar `GL_FIXED` nas variantes `x` do GL (o Adreno 130 faz a transformação
   de vértices no hardware; o CvS2 já manda coordenadas de tela, então o
   caminho quente é o empacotamento/estado).

## 4. Próximos passos concretos (F0/F1)

- [ ] F0.1 — provar o pipeline do SDK oficial nesta árvore: copiar o mínimo do
      `conftest`/`sa1` (AEEModGen/AEEAppGen, `EGL_1x.c`, `GLES_1x.c`,
      `GLES_ext.c`, `elf2mod.x` + `wine elf2mod.exe`), gerar um `.mod` de hello
      world e rodar no `zeebx`. (SDK em `~/projects/zeebo_demoscene/vendor`.)
- [ ] F0.2 — medir no zeebx um `.mod` com BSS/heap grande (16 MB) e
      `GETRAMFREE`; decidir onde a RAM do jogo vive (`CVS2_RAM_BASE`).
- [ ] F0.3 — spike do renderer: ler `rd_gl1.c`/`rd_gl1_tex.c` inteiro, mapear
      cada chamada para GLES 1.0-CM + extensões reais; protótipo desenhando um
      frame salvo (`rd_frame_file.c` / `CVS2_RDSAVE`) no zeebx.
- [ ] F1 — CMake/`BUILD_ZEEBO`: compilar os programas DC (`-DCVS2_DC=ON`,
      `--dc`) com `arm-none-eabi-gcc -march=armv6 -mcpu=arm1136j-s
      -mfloat-abi=soft`, frente `ports/port/zeebo/` mínima (sem áudio) e
      `CVS2_RAM_SIZE=0x01000000`; gate: primeiro frame do aviso de memory card
      igual ao `refrun/shot_60.bmp`.
- [ ] Depois: áudio (`snd_drv.c` + saída BREW), IHID/Z-Pad, PAK/IFileMgr,
      perf (soft-float), save/VMU.

## 5. Dúvidas abertas

- Aceita `-DCVS2_DC=ON` sem `CVS2_ARCADE`? Ver `CMakeLists.txt` (o `CVS2_DC`
  controla o programa DC; o PSP usa `PSP` e `cvs2_executable(cvs2dc dc)`).
- `naomi_map_ram()`/`host_ram_size` no Zeebo: BSS estático no `.mod` vs
  `MALLOC` + base escolhida (ver `naomi_board.c` e `psp_mem.c`).
- `rd_gl1_tex.c` decodifica PAL4/PAL8/565/4444/mips na CPU; com
  `OES_compressed_paletted_texture` dá para subir PAL4/PAL8 sem expandir (mas
  o formato do PVR2 já chega des-twiddled em `RD_TEXTURE.texels`).
- `snd_drv.c` no ARM11 sem VFP: o driver é C puro; medir o custo por frame de
  áudio (o SA1 resolveu áudio com `IMedia` pré-codificado, não síntese em
  tempo real — aqui o AICA é sintetizado/emulado, como no PSP/3DS).
