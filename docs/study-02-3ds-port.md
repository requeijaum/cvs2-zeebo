# Estudo 02 — o port de 3DS (ARM11) e o que serve para o Zeebo

Fonte: `ports/port/ctr/` (main_3ds.c 1675, ctr_render.c 9060, ctr_audio.c 1035,
ctr_stream.c 756, ctr_rom.c 812, ctr_alloc.c 108, ctr_memcpy.c 66, ctr_code.c 150,
ctr_options/art/net/save/prof/...), `ports/3DS.md`, `ports/CMakeLists.txt` (ramo
`NINTENDO_3DS`), `ports/port/ctr/programs_bss.ld`, `port/data/arm_u32.tsv`.

## 1. 3DS x Zeebo: a mesma CPU, mundos diferentes

| | 3DS (Old / New) | Zeebo |
|---|---|---|
| CPU | ARM11 MPCore, 1 core no Old (268 MHz), 3 cores no New (804 MHz); **VFPv2 (float em hardware)** | 1× ARM1136J-S (ARMv6) @ 528 MHz; **alvo sem VFP: compilar soft-float** |
| RAM | Old 128 MB (64/80 MB por processo), New 256 MB | heap BREW ≤ 32 MB (inclui o `.mod`) |
| GPU | PICA200 com **shaders** (citro3d; `ctr_render.v.pica`) | Adreno 130, **GLES 1.0-CM fixed-function** |
| Framebuffer | 240×400/800 (top), RGB8/BGR8 | 640×480 RGB565 nativo |
| Áudio | NDSP + ARM7 JIT (core 1) | QDSP-5 via BREW (IMedia), 1 core |
| Storage | SD via FS, `sdmc:/3ds/cvs2` | NAND 1 GB / SD via IFileMgr, `fs:/` |
| Entrada | hidScanInput (botões + touch) | IHID/Z-Pad + USB HID |

Ou seja: mesma família de instruções (ARMv6, 32-bit), mas o 3DS tem FPU, 3 núcleos
e GPU programável; o Zeebo tem **1 núcleo, sem FPU, GLES 1.0 fixo e 32 MB**.
Nada que dependa de VFP, de shader, de 2º núcleo ou de >32 MB transfere.

## 2. Build e ABI (pontos que valem no Zeebo)

- Compilador do 3DS é devkitARM; o C do jogo é compilado com **`-fno-short-enums`**
  (`HOST_ABI`), porque o SHC (Hitachi) usa enums de 4 bytes e o GCC ARM os encolhe
  quando pode — structs do jogo/layers compartilham enums. No Zeebo (arm-none-eabi)
  teremos o mesmo problema, então o mesmo `-fno-short-enums` para o jogo e para os
  layers que compartilham structs (`nl_am.c`, etc.), e `--no-enum-size-warning`.
- `CMAKE_SYSTEM_PROCESSOR MATCHES "^arm"` já liga `port/data/arm_u32.tsv` (o
  `fmac.py` reescreve o C para converter float→unsigned como o SHC: `sh_u32()`,
  porque no ARM a conversão float→unsigned trunca negativo para 0). Qualquer build
  ARM (incluindo o Zeebo) tem que aplicar isso aos programas.
- 3DS é ILP32 com ponteiros de 32 bits; o CvS2 guarda endereços da RAM do jogo em
  32 bits. O Zeebo também é ILP32 ARM.
- O divisor de 0 por `__aeabi_*div` (`divzero_arm.c`) e as corrotinas
  (`coro_arm.c`) já são os mesmos arquivos que o Zeebo usaria (o MiSTer ARM já usa).

## 3. Memória do 3DS (o que fazer no Zeebo)

`main_3ds.c`:
- mapeia a RAM do jogo com `svcControlMemory` em `NAOMI_RAM_BASE` (= `CVS2_RAM_BASE`,
  default `0x0C000000`); tenta 32 MB (`NAOMI_RAM_SIZE`) e, se não couber, cai para
  os 16 MB do Dreamcast (`DC_RAM_SIZE`, `host_ram_size = 16 MB`);
- `programs_bss.ld` empilha o `.bss` dos 4 programas (arc/us/test/dc) num overlay
  de 2 MB **abaixo** da RAM do jogo (`CTR_PBSS_BASE = RAM_BASE - 2 MB`), porque
  só um roda por vez e cada `main()` zera o seu;
- resto vira heap (`__ctru_heap`) + heap linear de GPU (`LINEAR_SMALL/LARGE`),
  `CACHE_RESERVE` e `HEAP_RESERVE` (11 MB) reservados para o jogo; o cache de ROM
  (`naomi_rom_cache_bytes`) pega o que sobra do heap livre;
- `naomi_rom_short = heap_short` (callback que diz "heap curto") e
  `ctr_alloc.c` envolve `malloc/calloc/realloc` para, ao falhar, pedir memória ao
  cache de ROM (`naomi_rom_room`) antes de parar com mensagem;
- `ctr_memcpy.c` (`CVS2_MEMCPY_FAST=1`) acelera memcpy com ldm/stm; no Zeebo,
  medir antes (ARM11 tem cache pequena; o compilador pode gerar melhor).

No Zeebo, `naomi_map_ram()`/`host_ram_size`/`alloc` não têm MMU própria: a RAM do
jogo terá que ser BSS do `.mod` ou bloco `MALLOC` do BREW — e o `.mod` inteiro
entra no heap de 32 MB. O truque do 3DS de `RD_SHARED_POOL` (pool de triângulos
compartilhado, 496 KB no lugar de ~9 MB) é obrigatório lá também.

## 4. Laço, threads e timing

- Laço: `while (aptMainLoop()) { hidScanInput(); ...; naomi_run_frame(); ...;
  ctr_audio_frame(); }`. Um quadro do jogo por iteração.
- Um `naomi_run_frame()` = corrotina do jogo até o vblank. O 3DS usa
  `kmFlipFrameBuffer` (`ctr_render_frame`, via `host_present`) para fechar o
  quadro; o cabeçalho avisa que "a imagem aparece um quadro depois" — o render
  do 3DS trabalha em dois `RFRAME`/`RD_FRAME` (`rframes[2]`/`rd_frames[2]`).
- Old 3DS: serial (core 1 do som). New 3DS: `CVS2_PIPE=1` põe listas/áudio no
  core 1 e render no core 2 (thread), `CVS2_LISTS_CORE1`, `ctr_render_reserve()`
  antes do heap. **Zeebo não tem isso: tudo serial num core**, como o Old 3DS.
- O som do 3DS sai em `ctr_audio.c`: NDSP, 8 buffers de 2048 amostras, ~3
  quadros de antecedência, `SND_RATE=44100`, `FRAME_SAMPLES=SND_RATE/59.94`, um
  `snd_frame()` por quadro (e `snd_frame_extra()` quando o jogo atrasa). No
  Zeebo isso vira um anel PCM alimentado no tique de 60 Hz (BREW IMedia/ISound).
- O 3DS usa `svcGetSystemTick`/`svcSleepThread` para tempo; o Zeebo não tem
  `GETUPTIMEMS` no `.mod` (contador próprio via `GETTIMESECONDS`/timer BREW).

## 5. Render do 3DS — o que aproveitar como ideia

`ctr_render.c` é 9 060 linhas e **não é portável**: usa shader PICA
(`ctr_render.v.pica`), citro3d, `C3D_Tex`, 2º núcleo. Mas o desenho é o mesmo do
`rd.h`, e as decisões de lá ensinam o backend GLES:

- **Profundidade**: PICA tem 24 bits de float; mesmo assim o port corta o range de
  1/w em até **16 slices** (`MAX_SLICES`, `slice_lo[]`, `SLICE_SPAN 2048`), porque
  "sprites a 1 bit um do outro" não cabem. O Zeebo tem **profundidade 16 bits**
  (pior), então o layout de profundidade precisa de atenção: o `rd_gl1.c` resolve
  com range 3D uniforme + slots por 1/w "flat" fora do range (`layout_depth`,
  `SLOT_STEP=4`) — mas com 16 bits o passo precisa ser conferido nos sprites
  empilhados (HUD, pausa, cenários em camadas). Alternativa: slices como no 3DS
  (redesenhar a lista por fatia com `glDepthRange`/clear), mais barato em Z mas
  custa draw calls/clear.
- **Texturas**: `GTEX` cache LRU de 4096 texturas, `gt` por `RD_TEXTURE*` + serial;
  converte PAL4/PAL8 (o 3DS faz lookup de paleta por *fragment lighting*!), 565,
  4444, mips até 8×8, `alpha_bleed`, `pad_texels` (VQ/twiddled); no Zeebo o
  `OES_compressed_paletted_texture` faz PAL4/PAL8 direto e não há shaders; o
  `rd_gl1_tex.c` (416 linhas) já converte os formatos para GL1 e é o ponto de
  partida natural.
- **Estados/batches**: o 3DS monta `BATCH`es por estado, indices, e usa
  `GL_COMBINE` equivalente (C3D_TexEnv) para textura × cor do vértice × offset ×
  fog. No GLES 1.0 do Zeebo há `ARB_texture_env_combine`/`crossbar` (2 units) e
  `glTexEnvx` funciona — dá para mapear igual ao `rd_gl1.c` (unit 0 textura, unit 1
  offset/fog).
- **GPU T&L de modelos**: só o 3DS/PSP usam `rd_gpu_tl` (`rd_gpu_take`, `NL_MESH`,
  `rd_gpu_mesh_make`). O CvS2 NAOMI já manda coordenadas de tela prontas; o GLES
  1.0 do Zeebo tem T&L de hardware (`GL_FIXED`+matrizes) mas o caminho quente do
  jogo é 2D/screen-space — provavelmente não precisamos de `rd_gpu_tl`.
- **Ponteiros de estado inválidos**: o 3DS tem `ctr_render_alive`, watchdog de GPU,
  `ctr_gpuprobe.c`, `ctr_regcheck.c` — tudo específico de PICA.

`ports/3DS.md` (comportamento): top screen 640×480 (1:1 no New 3DS com 800 colunas),
CIA/3dsx, 2 telas, tela de baixo para controles/test menu; netplay delay-based;
`cvs2.cfg`/`env.txt`. É o mesmo modelo de UX que queremos (menos o touch).

## 6. I/O e dados no 3DS

- Disco Dreamcast: imagem → `dc_image_pack` → `CVS2DISC.PAK` (220 MB) em
  `sdmc:/3ds/cvs2/disc/`; leitura num **thread de read-ahead** (`ctr_stream.c`,
  3 peças, `PIECES 3`; `ctr_rom.c` para o ROM arcade em blocos de 64 KB).
  Threads e FS do 3DS (svc/`FSFILE_*`) não existem no BREW; lá será `IFileMgr`/
  `IFile` + (se o BREW cooperativo permitir) um IThread de leitura. A alternativa
  é o mesmo PAK lido sob demanda no tique.
- Saves: `ctr_save.c` adia e grava em lote (`ctr_save_later/flush`); no Zeebo o
  FS é `fs:/` com `udata/` ≤ 64 KB — cvs2.cfg (27 chaves) e cards VMU
  (`dc_vmu.c`) cabem.
- Rede: 3DS implementa netplay delay-based (`ctr_net.c`, `ctr_netmenu.c`),
  reutiliza `port/net/*` e `port/ext/monocypher`; o Zeebo não tem socket nativo
  (Wi-Fi/USB, resolver depois).

## 7. O que reaproveita direto e o que descartar

Reaproveita (já é portável / ARM):
- `port/sys/coro_arm.c`, `divzero_arm.c` (ARM32 genérico; 3DS e MiSTer usam);
- `port/dc/*` (imagem CHD/GDI/CUE/ISO, pack, patch EN `dc_vcdiff`, VMU, ADX);
- `port/naomi/*` (board, EEPROM/backup, state/rollback) — com o mapa de RAM próprio;
- `port/nl/*` + `port/render/rd.c` + `rd_list.h` (com `RD_SHARED_POOL`);
- `port/snd/*`: `snd_drv.c` + `aica.c` (driver AICA em C; o path PSP/MiSTer) — no
  Zeebo, sem VFP e sem 2º core, evita o JIT ARM7 do 3DS;
- `port/data/arm_u32.tsv` e o `fmac.py` (correções de conversão float→unsigned).

Descarta (ou reescreve):
- `ctr_render.c` (PICA/citro3d/shader) → escrever `rd_gles.c` sobre GLES 1.0-CM,
  usando `rd_gl1.c`/`rd_gl1_tex.c` como base e as ideias de profundidade/estados;
- `ctr_audio.c` (NDSP/2º core) → saída PCM BREW;
- `main_3ds.c` (apt/libctru/memória/threads) → `main_zeebo.c` (BREW/AEEApplet);
- `ctr_stream.c`/`ctr_rom.c` (FS 3DS) → leitura IFileMgr/PAK;
- `ctr_code.c` (JIT em memória executável), `ctr_prof/*` (perf counters PICA),
  `ctr_art.c`/`ctr_options.c` (UI touch da tela de baixo).

## 8. Números do 3DS para calibrar expectativa

- Old 3DS (ARM11 **268 MHz**, 1 core no jogo, VFP): "roda bem" em CIA/3dsx, com
  64/80 MB; o port precisa do Fallback de 16 MB (`DC_RAM_SIZE`) no 3dsx.
- New 3DS (804 MHz, `CVS2_PIPE=1`): speedup + 2º core para listas/render.
- Zeebo: 528 MHz (~2× o Old 3DS), mas sem VFP e sem 2º core. O trabalho que no
  3DS é float no hardware vira chamada `__addsf3`/`__mulsf3`; `rd.c`, `nl_obj.c`,
  `nl_tex.c`, `nl_matha.c` e o próprio C do jogo são os suspeitos. Medir com o
  zeebx (instruções/perfil) antes de estimar.

## 9. Próxima ação sugerida

1. F0.1: pipeline oficial (AEEModGen/AEEAppGen + `sdk40/src/{EGL_1x,GLES_1x,GLES_ext}.c`
   + `elf2mod.x`+wine) → `.mod` mínimo no zeebx.
2. F0.2: medir heap/BSS (16 MB) no zeebx; testar `CVS2_RAM_SIZE=0x01000000` e o
   `RD_SHARED_POOL` (8192) num `.mod` com `rd_list.h`.
3. F0.3: protótipo `rd_gles.c` desenhando um frame salvo (`CVS2_RDSAVE`/`rd_frame_file`)
   no zeebx, comparando com `refrun/shot_*.bmp`.
