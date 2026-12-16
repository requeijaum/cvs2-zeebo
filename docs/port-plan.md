# CvS2 no Zeebo — plano de port (grounded)

Fontes: `docs/README-upstream.md`, `ports/README.md`, `ports/3DS.md`,
`ports/PSP.md`, `ports/NETPLAY.md`, `~/projects/zeebo-emulator/docs/hardware-map.md`,
`~/projects/sonic-adventure-zeebo/ports/zeebo/` (docs `zeebo-platform.md`,
`apis-graficas-zeebo-2026-11-25.md`, `zeebo-port-roadmap.md`, Makefile, app.c,
platform/brew_egl.c, tools/), dumps de GL do console real
(`zeebo-gl-extensions-dump-*-hardwarelandia.txt`), brief original do projeto
(não versionado).

**Decisão (Rafael): NÃO usar ZSDK. Usar a SDK oficial do BREW/Zeebo**, pelo
mesmo pipeline já validado no `sonic-adventure-zeebo`.

## 1. O que é o port

Não é emulador: `src` (C decompilado, byte-matching com os discos
NAOMI/Dreamcast) + `ports/port/` (placa NAOMI, camada DC, som AICA,
rede, abstração de render `rd.h`) compilados para ARMv6 e uma frente Zeebo
(BREW: IShell/IDisplay/IHID/IFile + EGL + GLES 1.0-CM core, com extensões).

Já existem 4 frentes que servem de template:

| Frente | CPU | Render | Memória | Observação |
|---|---|---|---|---|
| `port/sdl` (PC/Linux) | x86 | SDL_GPU / GL1 / soft | ~gb | referência de comportamento |
| `port/ctr` (3DS) | **ARM11 ARMv6** | PICA200 próprio (9k linhas) | 128/256 MB | mesma família de CPU; `-mtune=arm1136jf-s` já usado |
| `port/psp` | MIPS | GE (listas) | **32 MB livres** | só versão Dreamcast, 16 MB de RAM, stream do disco |
| `port/mister` | ARM32 Linux | GL1 (`rd_gl1.c`) + `rd_gl1_tex.c` | 512 MB | `coro_arm.c`/`divzero_arm.c` já prontos |

O port do Zeebo é, portanto: frente nova em `ports/port/zeebo/` (modelo
`ctr`/`psp`) + backend `rd_*` sobre GLES 1.0-CM/extensões verificadas + leitor/pack de disco (modelo
`ctr_stream.c`/`psp_reader.c`) + som PCM (modelo `psp_audio.c`/`ctr_audio.c`).

## 2. Hardware Zeebo — fatos verificados

- SoC Qualcomm MSM7201A: ARM1136J-S (ARMv6) @ 528 MHz; ARM9 baseband (não roda jogo); QDSP5.
- GPU Adreno 130 (classe Q3Dimension): **GLES 1.0-CM core exposto no aparelho**, sem shaders; extensões testadas, tile-based 8 bins @ VGA.
  **1,6 M triângulos/s** e **~63 Mpx/s texturizados** (DevGuide 0.97; os 4 M tri/s do datasheet são teto de chip).
- RAM: 160 MB físicos; o Dev Guide limita o heap de cada app BREW a **32 MB**, com o módulo já carregado antes de iniciar (§5.1). O limite do app, não a RAM física, governa o orçamento. A GPU ainda tem SRAM interna própria (256 KB; §3.1).
- Vídeo: composto 640x480 4:3 PAL-M/NTSC. **Bate 1:1 com o framebuffer 640x480 do CvS2** (RD_WIDTH/RD_HEIGHT).
- Áudio: estéreo, 8 canais simultâneos MP3/ADPCM/MIDI/CMX; saída via BREW/IMedia.
- Storage: 1 GB eNAND (FS compartilhado, save ≤ 64 KB) + slot SD; 3× USB 2.0 host (HID).
- Controle Z-Pad: D-pad + 4 botões de face + ZL/ZR (seis ataques) + Start/Select.
  Validar o mapeamento IHID no hardware; o SA1 tem código e UIDs de referência.
- Ferramentas locais: SDK oficial em `~/projects/zeebo_demoscene/vendor`
  (99 MB: `brew40/sdk/inc` BREW 4.0.2, `brew40/sdk/inc/gles/{gles_1_0,gles_1_1}`,
  `inc` + `shadow40/inc` (10.930 headers), `sdk40/src/{EGL_1x,GLES_1x,GLES_ext}.c`,
  `zeebo/samples/samples/conftest_source/conftest/{AEEModGen,AEEAppGen}.c`,
  `toolset/bin/elf2mod/src/gnu/elf2mod.x` + `toolset/bin/elf2mod.exe`), `wine` instalado,
  `arm-none-eabi-gcc` instalado, `zeebx-emu-copytex/target/release/zeebx` (gates
  headless) e `zeebx` Qt 0.6.0 (interativo).

## 2b. SDK oficial BREW/Zeebo — pipeline validado no SA1

O `sonic-adventure-zeebo/ports/zeebo/` é a referência de como montar um `.mod`
com a SDK oficial BREW/Zeebo:

- **Compilação** (`ports/zeebo/Makefile`): `arm-none-eabi-gcc` com
  `-march=armv6 -mcpu=arm1136j-s -Os -fno-builtin -ffreestanding -nostdinc
  -fno-common -ffunction-sections -mapcs-frame -mno-thumb-interwork
  -ffp-contract=off -DDYNAMIC_APP -DBREW_STATIC_APP -DAEE_SIMULATOR=0
  -D'__declspec(x)='` e includes `-I$(VENDOR)/shadow40/inc -I$(VENDOR)/inc
  -I$(VENDOR)/brew40/sdk/inc -I$(VENDOR)/brew40/sdk/inc/gles/gles_1_1` + os
  headers do compilador. Libc própria (`zlibc.c`, `platform/string.c`,
  `platform/softfloat.c`); nada de newlib.
- **Link + empacotamento**: `arm-none-eabi-ld --emit-relocs -T
  $(VENDOR)/toolset/bin/elf2mod/src/gnu/elf2mod.x`, depois `wine
  $(VENDOR)/toolset/bin/elf2mod.exe` → `.mod`; `.mif` por `tools/gen_mif.py`
  (CLSID de exemplo 0x0BE07003 no SA1; o CvS2 terá o seu).
- **Fontes do SDK que entram no link**: `EGL_1x.c`, `GLES_1x.c`, `GLES_ext.c`
  (`$(VENDOR)/sdk40/src`) e `AEEModGen.c`/`AEEAppGen.c` (sample `conftest`).
  O applet segue o ciclo `AEEClsCreateInstance` → `AEEApplet_New` →
  `EVT_APP_START` → `ISHELL_SetTimer` (o SA1 usa acumulador de fração de ms
  para 60 Hz: 16,17,17,16...).
- **EGL**: `platform/brew_egl.c` do SA1 usa `EGL_Init`/`GLES_Init` (wrappers
  do Developer Guide §7.3), não `ISHELL_CreateInstance(AEECLSID_GL)`; um único
  contexto para a vida do applet; janela = DIB do IDisplay; `dynres` via
  `eglSetSurfaceScaleQUALCOMM`/`eglSurfaceScaleEnableQUALCOMM` por
  `eglGetProcAddress`.
- **Real hardware (dumps de 25/11/2026)**: `GL_VERSION` = `OpenGL ES 1.0-CM`,
  `AEEIID_GLES10` NON-NULL e `AEEIID_GLES11` NULL ao consultar o EGL QEGL —
  logo as funções `GL11_FUNC_*` do wrapper (`glTexParameteri`, `glTexEnvi`)
  são no-op sem interface 1.1. O projeto SA1 contorna isso com funções GLES 1.0
  `x`/`xv` ou extensões por `eglGetProcAddress`; não assumir que o header GLES 1.1
  significa que todas as funções estão implementadas no aparelho.
  `GL_DEPTH_BITS`=16, `GL_STENCIL_BITS`=0, `GL_MAX_TEXTURE_SIZE`=1024,
  `GL_MAX_TEXTURE_UNITS`=2, mipmap até nível 10. Extensões reais (24):
  `OES_compressed_paletted_texture` (PAL4/PAL8!), `OES_draw_texture`,
  `ARB_vertex_buffer_object` + `OES_vertex_buffer_object` +
  `QUALCOMM_vertex_buffer_object`, `OES_fixed_point`, `OES_single_precision`,
  `ARB_texture_env_combine/crossbar/dot3`, `ARB_texture_mirrored_repeat`,
  `ATI_texture_compression_atitc`, blends EXT (minmax/subtract/separate).
  **Ausentes**: FBO, `glGenerateMipmapOES`, `OES_query_matrix`, cube map,
  point parameters. EGL: `surface_scale`, `surface_rotate`, `EXT_swap_control`.
- **Sem VFP**: o Zeebo usa ARM1136J-S, não a variante `JF-S`; o build oficial
  do port é `-mfloat-abi=soft`, e `tools/novfp.sh` exige zero instruções VFP no
  ELF. O Developer Guide §7.3 também alerta que operações float podem ser
  emuladas por software em plataformas ARM e custar muito. A afirmação anterior
  de que “VFPv2 derruba o watchdog” não tem log primário anexado; tratá-la como
  não verificada, sem mudar a decisão de compilar sem VFP.
- **Tempo/log**: `GETUPTIMEMS` não existe no `.mod` (retorna 0); usar timer
  próprio/`GETTIMESECONDS`. Log por `DBGPRINTF` + `zlog` com orçamento.
- **Memória/pilha**: heap ≤ 32 MB e o `.mod` inteiro é carregado nele; a pilha
  default do applet é 32 KB — o SA1 roda o jogo numa corrotina com pilha no
  heap (128 KiB, pico medido 19 KB) e usa `MALLOC` do BREW via `zlibc.c`.
  `GETRAMFREE(&total,&maior)` disponível para medir o heap.
- **I/O e áudio**: `IFileMgr`/`IFile` (FS BREW; saves em `udata/` ≤ 64 KB;
  NAND 1 GB + SD), `IMedia` para MP3/ADPCM/PCM (limite do DSP: 4 objetos
  codificados simultâneos), `IHID` para Z-Pad e USB HID (mapeamento de botões
  Z-Pad já documentado: 4 face + ZL/ZR + Start/Back; UIDs `0x0106c3fe..`).
- **Sobreposições**: o SA1 tem loader de `.ovl` + flush de cache via
  `IMemCache1` (CLSID `0x0106e415`), necessário porque dados/código são
  grandes e o heap é 32 MB. O CvS2 tem 1,6 MB (arcade) / 2,4 MB (DC) de código
  e precisa ver se cabe residente ou se usa o mesmo truque.

Consequências para o CvS2 (revisão do plano):

- O renderer deve ser escrito contra **GLES 1.0-CM** com variantes `x`
  (`GL_FIXED`) e extensões reais (VBO OES/ARB, paletted texture, draw_texture),
  não contra GLES 1.1 "de header". `OES_compressed_paletted_texture` cobre
  PAL4/PAL8 do PVR2 sem conversão — grande ganho para sprites do CvS2.
- Nada de stencil (0 bits no dump): verificar se o `rd.h`/`nl_strip` do CvS2
  usa stencil/modifier volumes (o PVR2 usava); se usar, reimplementar sem
  stencil (alpha/ordenador) ou render target sem stencil.
- Sem render-to-texture/FBO.
- Orçamento de CPU: soft-float é caro; o caminho quente do CvS2 (2D
  screen-space já calculado por frame pela lógica do jogo, mais `nl_obj.c`/
  `nl_matha.c`?) precisa ser medido; candidatos a inteiro/fixed-point como no
  SA1 (`zfpu.c`, tabelas de seno, sqrt inteiro).
- Licença: o port SA1 é derivado de decomp sem licença declarada; serve como
  referência de receita e fatos, não copiar código. Nosso upstream (CvS2) é
  AGPL-3.0.

## 3. Correções ao brief do Qwen

| Brief | Realidade |
|---|---|
| "128+32 = 160 MB para o app" | **≤ 32 MB** (RAM+VRAM+binário .mod). Mesmo teto do PSP. |
| "GPU Adreno 200" (1ª msg) / "Adreno 130" (2ª) | Adreno 130 (Q3Dimension), GLES 1.0/1.1 fixed-function. |
| "fill rate 63 Mpx/s; 640x480@59.79 = 18.4 Mpx/s por camada → ~3,4 camadas" | número confere; pré-composite de cenário é opção, medir antes. |
| "port 3DS só delay-based; ARM11 528 MHz daria rollback no Zeebo" | delay-based no 3DS é custo de CPU **e** de tela fixa; o Zeebo tem 1 núcleo ARM11 @ 528 MHz e 32 MB. Rollback = fase 7, não premissa. |
| "6 botões físicos exatos no Z-Pad" | 4 face + ZL/ZR, provável; validar mapa HID. |
| "dataset arcade 152 MiB; 160 MB de RAM dá pra manter tudo residente" | 152 MiB não cabem em 32 MB; stream obrigatório (IFile/PAK), como PSP/3DS. |
| "ZeeboNet morreu → Wi-Fi USB/PPP" | verdade; netplay fica para depois (USB-Ethernet/Wi-Fi HID ou sdio). |

## 4. Orçamento de memória (hipótese de trabalho; medir em M0/M1)

Teto documentado: **32 MiB de heap BREW por applet**, com o `.mod` inteiro já
carregado dentro dele e menos disponível por causa dos serviços que continuam
ativos. As notas SA1/CvS2 citam 30,4–30,5 MiB com a Z-Wheel suspensa, mas o log
cru dessa medição não foi localizado; tratar como provisório.

Ponto contábil: o `elf2mod` usado nos ports observados materializa `.bss` como
zeros no arquivo `.mod`. Se reservarmos 16 MiB de RAM do jogo como array `.bss`,
esses 16 MiB já estão dentro do módulo carregado — não somar “módulo+BSS+RAM”
três vezes. Eles aumentam, porém, o tamanho do módulo e reduzem o heap restante.

    Disponível em runtime:          GETRAMFREE / maior bloco (medir no Zeebo)
    Módulo BREW (text/data/bss):     medir; incluir backing da RAM se for .bss
    Listas RD:                       pool compartilhado reduzido (3DS/PSP), medir
    Cache/stream do disco DC:        limitado e encolhível; pack não residente
    AICA/RAM de áudio:               medir o que a versão DC realmente usa
    Texturas/render buffers/GLES:    medir; framebuffer 640x480 RGB565 = 600 KiB
    Pilhas/frente/alocações temporárias: medir high-water e maior bloco

Consequências: só a versão **Dreamcast**; o backing da RAM de jogo deve ser
explícito e o custo completo deve vir de medição, não de uma soma que duplica
`.bss`. A leitura do CHD/PAK deve ser paginada; o CHD ATEAM tem 188.072.633 B,
com 226.902.473 B de payload de arquivos na extração atual. Mantenha imagem e
assets em armazenamento; o working set vivo precisa ser medido durante uma luta.

## 5. Fases

- **F0 — bancada**: app `.mod` mínimo pelo SDK BREW oficial no zeebx; medir o heap/BSS no console real,
  bloco contíguo de 16 MB, EGL/GLES1.0-CM 640×480, IFile/PAK e IHID. Registrar
  o limite de frame timing do Dev Guide (35 fps contra lógica DC ~59,94 Hz).
- **F1 — compila o jogo**: build ARMv6 soft-float (`-march=armv6 -mcpu=arm1136j-s
  -mfloat-abi=soft`, `-fno-short-enums`) do C decompilado (DC) +
  `port/naomi` + `port/dc`, sem frente: `main()` como coroutine (`coro_arm.c`),
  `CVS2_RAM_SIZE=0x01000000`. Gate: quadros de referência idênticos ao port PC
  (ferramentas `port/tools/rd_frame_file.c`, `hostdiff.py`, `CVS2_SHOT`).
- **F2 — render GLES 1.0-CM**: backend de `rd.h` com vertex arrays e extensões
  VBO/PAL; texturas 1555/565/4444/PAL4/PAL8 no formato suportado (ou convertidas
  na carga), blend/depth/alpha test; não assumir stencil. Gate: frames iguais aos
  do PC/Linux em cenas e menus.
- **F3 — áudio**: `snd_drv.c` (driver AICA em C, o mesmo do 3DS/PSP) + mixer PCM
  para 44,1/48 kHz estéreo no backend de áudio BREW.
- **F4 — entrada**: Z-Pad (D-pad, 4 face, ZL/ZR = 6 botões, Start/Select) + HID USB.
- **F5 — frente**: tela de boot/menu, `cvs2.cfg`, saves ≤64 KB, PAK de disco.
- **F6 — performance**: medir Hz lógico e Hz mostrado em zeebx + hardware;
  reconciliar cadência DC (~59,94 Hz) com a nota do Dev Guide de 35 FPS para
  evitar flicker antes de fixar o ritmo. O Old 3DS é ARM11 com VFP e não prevê
  o custo soft-float do Zeebo.
- **F7 — extras**: patch de tradução ATEAM (o port já aplica `.dcp`), PT-BR em
  cima, netplay delay-based (3DS) e depois rollback se o orçamento permitir.

## 6. Riscos

1. **Memória** é o risco #1: 16 MB de RAM + código + stream + VRAM em ~30 MiB.
   Mitigação: versão DC, cache de stream encolhível (como `naomi_rom_room`),
   realocação de emergência, medir cedo em F0.
2. **Carregador/homebrew**: rodar `.mod` no hardware real depende do caminho
   de exploit/loader já usado pelos projetos Zeebo (zeebx para desenvolver).
3. **GLES sem shaders**: `rd.h` é feito para PVR2/GL1 fixed-function; cabe, mas
   PAL8/PAL4 e VQ twiddled precisam de unpack (3DS já faz na CPU).
4. **Fill rate**: 63 Mpx/s; cenário com 3+ camadas transparentes pode estourar.
   Medir; pré-composite em RAM como plano B.
5. **Áudio BREW**: 8 canais de hardware, mixer em software resolve.
6. **Licença**: upstream é AGPL-3.0; derivados distribuídos devem ser AGPL.
   Nenhum dado de jogo é incluído (usuário fornece o disco DC/CHD).
