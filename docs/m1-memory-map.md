# M1 — mapa da RAM Dreamcast no applet BREW

Status: M1 links and runs `dc_program.main`, RD/NL and GLES in HLE. The
relocatable 16 MiB arena and IFile/ADXF path work. The ordinary
orthographic/affine renderer left the stage black; the current experimental
homogeneous/guard-clipped path is still not a playable render. No complete match,
audio or physical-device validation yet. Current default no-smoke `.mod`:
22.880.236 B; optional `mem16-smoke` variant: 23.853.932 B.

The GLES punch threshold was corrected from `128 << 16` (128.0 in 16.16) to
`0x8000` (0.5 in 16.16; quantized alpha cutoff ≥128/255); build gates pass.
A fight frame had no `RD_PUNCH` triangles, so this is not the stage root cause.

A frame probe recorded 3,313 RD_SCENE-origin triangles, 148 RD_FRONT, 3,374
opaque / 0 punch / 565 translucent triangles and zero GPU groups. Game-side state
was HOME_ARCADE (`mode=0`), stage 0/type 4 in one run; `stage_head` had 31 models
and list 7 had 20 visible/in-screen work items pointing into it. Other seeded
runs selected type 3. `DC10POL.BIN`/`DC10TEX.BIN` were read completely. The stage
is present in the work lists; its missing art is downstream of game-side loading
and submission.

The upstream perspective contract is explicit: `rd_gl1` sets `w=1/z`, sends
`x*w`, `y*w` and raw UVs; `rd_soft` interpolates `u*z`/`v*z` and divides by z.
The old Zeebo path used screen-space ortho and affine UVs. The current path clips
scene triangles to a ±1200 px guard band, scales homogeneous W per triangle, and
uses an `rd_gl1`-style 16-bit linear depth map with four-unit margins. Its cheap
prepass scans raw RD_SCENE z values; off-screen and flat triangles remain in that
range, and flat-depth slots are not implemented. The `1e-30` cutoff only keeps
reciprocal W finite; it is not the game's near plane.

The guard-clip-only capture, from a pre-pacing-fix build, showed colored
regions on both sides, a black center seam and distorted art. The one-clip
depth-map run (RC 0, 205,075 virtual ms), also pre-fix, reached a fight HUD,
but its final background was still split gold/black and unrecognizable. Stage/team
selection differed between captures, so this is not a same-scene A/B. The cheap-prepass
run logged 3,662 timer firings versus 3,629 in the previous 205 s run; both runs
predate the start-to-start timer fix below, and the screens differed, so this
does not isolate renderer cost or current pacing.

A separate texture probe found 2,781/2,784 RGB565 triangle-centroid samples
nonblack at original UVs, while GL_REPLACE with original UVs stayed black and
forcing UV=(0.5,0.5) exposed flat gray samples. The exact sample/interpolation
discrepancy remains open. Latest build gates: `AEEMod_Load` offset 0 and zero
VFP; default no-smoke `.mod` is 22.880.236 B and optional `mem16-smoke`
`.mod` is 23.853.932 B. Both are experimental, not release. Zeebx 0.8.0
under Xvfb still exits with `GLXBadWindow`; those windowed probes are not clean-exit
validation.

## Contrato encontrado no upstream

- `ports/port/include/naomi_host.h`: `SH4_RAM_BASE = 0x0C000000`; o host traduz
  `HOST_RAM(a)` como `a - SH4_RAM_BASE + NAOMI_RAM_BASE`. O default do header é
  `CVS2_RAM_BASE=0x0C000000` e `CVS2_RAM_SIZE=0x02000000` (32 MiB para NAOMI).
  `ports/CMakeLists.txt` mantém esse default para a maioria dos ports; definir
  `CVS2_RAM_SIZE=0x01000000` explicitamente para DC-only.
- `ports/port/include/port_prefix.h` define `HOST_RAM_BASE=CVS2_RAM_BASE`;
  `include/system.h` traduz `RAM_ADRS(adrs)` para
  `adrs - 0x0C000000 + HOST_RAM_BASE` nos builds `HOST_PORT`.
- `ports/port/dc/dc_board.c` lê `1ST_READ.BIN` para
  `HOST_RAM(0x0C010000)`; esse executável DC é ligado no P1 `0x8C010000`.
- No caminho `TARGET_DC`, `src/tex_load.c` põe os dados de personagem em
  `RAM_ADRS(0x0C700000) + pl_id * 0x180000`: 1,5 MiB por lado. O `sys_data_load`
  DC em `src/system.c` carrega sprites/fonte/modelos nos endereços `0x0C48...`.
- Importante: `CHAR_LZ_ADRS=0x0DF30000` e a tabela `file_ram_tbl` com endereços
  `0x0D...` pertencem ao ramo arcade/NAOMI (`#else` de `TARGET_DC`) em
  `system.c`/`tex_load.c`. Não usar esses endereços como requisito de RAM do DC.

## Prova M0 mem16

A variante `CVS2Z_M0_MEM16` reserva `cvs2z_game_ram[0x01000000]` em BSS e
compila com os headers reais `naomi_host.h`, `port_prefix.h` e `system.h`. Nesse
probe, `CVS2_RAM_BASE` é o endereço relocável de `cvs2z_game_ram`; `m0_map_sh4`
usa `HOST_RAM` com bounds, e as asserções comparam também `RAM_ADRS` à mesma base.
`mem16-run` verificou:

- `0x0C000000 → base + 0`
- `0x0C010000 → base + 0x10000` (endereço onde `dc_board.c` carregaria `1ST_READ.BIN`)
- `0x0CFFFFFF → base + 0xFFFFFF`
- endereços logo abaixo da base e no limite superior são rejeitados;
  sentinelas lidas: `0x5A`, `0x69`, `0xA5`.
- um registro sintético com o mesmo layout de `HOST_RELOC { char *at; char *to; }`
  gravou no offset SH-4 `0x0C010100` um ponteiro para uma string estática do módulo;
  a leitura confirmou o mesmo endereço e conteúdo (`RAM-RELOC-PASS`). Isso
  exercita o layout/fluxo de um registro, mas não o array gerado pelo `gen_host.py`.
- Novo probe de símbolos relocáveis: um `HOST_RELOC` realista aponta `at` para
  `cvs2z_game_ram + offset` e `to` para string estática; `cvs2z_defsym_probe` é
  ligado com `--defsym=cvs2z_defsym_probe=cvs2z_game_ram+0x20000`. HLE passou a
  comparação com a arena BSS; `nm` mostrou arena em `0x10000` e defsym em `0x30000`,
  e `readelf -rW` confirmou relocações `R_ARM_ABS32`. Isso valida a técnica
  simbólica via elf2mod, não os arquivos produzidos pelo gerador real.
- A PAK de teste foi produzido com `dc_image_pack` do próprio upstream, compilado
  contra `libchdr`, lendo diretamente o CHD (sem `.gdi` intermediário). O log
  reportou 706 arquivos e 221.584 KB; a função leu de volta cada arquivo e
  conferiu CRC. PAK: `~/cvs2_data/cvs2-m1-pack/CVS2DISC.PAK`
  (SHA-256 `5b4893fb4f0bc40f3b915198d6e0f5b4330fea9d2582c0ff48bacd50f17a7ad3`).
- Auditoria independente do índice: magic `CVS2 PACK 1`, 706 entradas, 45 setores
  de índice; entrada `1ST_READ.BIN` no setor 110011, 2.387.249 B. SHA-256 dos
  bytes no PAK e do arquivo extraído coincide (`1e1cf17211e290faf097b505bffe4cf0362ee42802bb4122a07a0b15cbffac20`).
- Histórico: antes da migração para IFile, a M0 abriu o PAK pelo adaptador
  `cvs2_brew_image.c` (`dc_image_*`) e compilou `dc_gd.c`; esse caminho passou
  42 leituras/5 seeks, 2.387.249 B, FNV-1a32 `c8013fd9`, mas foi retirado do build.
- O build atual (sem `dc_gd.c`/GDFS): `cvs2_ifile_brew.c` abre o PAK por
  `IFileMgr`/`IFile`, resolve `1ST_READ.BIN` no índice e lê por handle direto;
  `cvs2_ifile_open/read/seek/close` mais `cvs2_dc_ifile.c` (`dc_gd_open/read_file/stop`)
  alimentam o `dc_init` real de `dc_board.c` para `HOST_RAM(0x0C010000)`.
  O HLE confirmou 2.387.249 B, FNV `c8013fd9`, leitura/seek e comparação dos
  primeiros 4096 B; `board_start` é stub e o SH-4 não foi executado. O teste
  também exercitou a PAK com duas aberturas (`dc_init` e o probe direto).
- A tabela de índice do PAK agora ocupa um buffer estático de 128 KiB no BSS do
  applet, fora da arena `cvs2z_game_ram`; antes ficava em `+0x00800000`, uma faixa
  reutilizada pelo jogo durante cargas. A/B HLE eliminou misses repetidos e
  `syBtExit`. O índice JP de 788 arquivos usa 100.864 B (30.208 B livres).
- A build HLE abriu e leu `DC10POL.BIN`/`DC10TEX.BIN` do PAK JP por inteiro
  (12.096/42.180 B), mas a cena continua preta; a investigação agora é do caminho
  de submissão/render do cenário, não de ausência desses arquivos.
- O smoke GLES do mem16 (`cvs2_gles_smoke.c` + `cvs2_rd_gles.c`) monta um
  `RD_FRAME`/`RD_TRI` e o backend percorre as listas, aplica blend/depth/alpha e
  desenha em `GL_FIXED` via `glVertexPointer`/`glColorPointer`/`glTexCoordPointer`/
  `glDrawArrays` (com `glOrthox(0,640,480,0)`). Também decodifica na CPU
  ARGB1555/RGB565/ARGB4444/PAL4/PAL8 para `GL_RGBA`. Em zeebx com
  `ZEEBX_CONSOLE_GL=1`, o smoke com quad ARGB1555 (vermelho/verde/azul/branco) e
  quad PAL4 (amarelo/ciano/magenta/preto) bateu as oito cores em BMP e `.gl.bmp`;
  ainda faltam caminho nativo 16-bit/paletted, offset/fog, mips e ordenação fina.
- `cvs2_gdfs_ifile.c` implementa a superfície ABI `gdFs*` que o código decompilado
  ainda chama (`gdFsInit/Open/GetFileSize/Seek/Read/Close/GetStat` etc.), no
  padrão `zgdfs.c` do SA1, sem compilar `dc_gd.c`/GDFS upstream: tudo passa por
  `cvs2_ifile_*`/IFile. O HLE confirmou `gdFsOpen("1ST_READ.BIN")`, tamanho,
  `gdFsSeek(0,0)`, leitura de 2 setores e comparação dos 4096 B.
- Um harness compilado com `dc_image.c` e `libchdr` do upstream montou o mesmo PAK
  pelo leitor real (`dc_image_mount`), encontrou 706 arquivos e leu `1ST_READ.BIN`
  por `dc_image_file` + `dc_image_read`: LBA 155011, 2.387.249 B. O arquivo de
  saída passou `cmp` byte a byte e SHA-256 contra a extração. Isso valida o leitor
  upstream no host; a adaptação BREW/IFileMgr é validada separadamente no probe M0 abaixo.

`MEM16_MOD`: 22.880.236 B (build padrão sem `cvs2_gles_smoke.o`);
`mem16-smoke`/`mem16-smoke-run` deixam o teste GLES opcional e medem
23.853.932 B. O `smoke_frame` (0xeca8c B) foi retirado do BSS padrão,
economizando 973.696 B no módulo; `first_frame` fica por ser o RD_FRAME real
que o jogo usa. Ambos passaram `AEEMod_Load`=0 e zero VFP no Zeebx.
Zeebx reporta ~64 MiB livres, o que não mede nem impõe o heap BREW físico
de 32 MiB.

O applet liga o caminho NL/RD 2D real, avança `dc_program.main` uma vez por
timer one-shot BREW e envia as listas RD ao GLES. Sem input, o boot fica no
aviso japonês de cartão; Start (IHID UID `0x0106c402`) avançou por créditos/ADX
até GroovePoint Ranking em 30 s no build HLE pré-correção de pacing. Com a
sequência scripted Start/B1, a mesma série antiga de builds chegou a uma luta
1P vs CPU; aos 195 s havia ação de combate, sem fault. Esses tempos/rota precisam
ser revalidados no build atual. O cenário permanece preto e o HUD/portraits têm
artefatos. O split preto/laranja
antigo não era textura: `RD_FRAME.background` fornece três cantos de um plano,
mas o primeiro backend GLES desenhava só aquele triângulo e deixava o clear color
de teste aparecer na outra metade. Agora extrapola o quarto canto e desenha o
quad; o startup limpa o framebuffer e reseta caches NL/RD. Heap e maior bloco
físicos seguem sem medição.

Depois do rearm start-to-start, uma rota HLE por `--keys` chegou a uma luta
Ryu vs. Rolento aos 215 s. A captura `$CVS2_DATA/cvs2-m0-pacing-profile-215s.bmp`
mostra os sprites sobrepostos no centro, HUD/First Attack, fundo preto e seam
vertical; não houve partida completa. Na janela `waits=4410`, o perfil mediu
`avg_period_us=242260`, `work_ms=16913`, `game_ms=1915`, `rd_submit_ms=14439` e
`swap_ms=559`. Esse tempo é do caminho CPU/submissão GLES em HLE, não GPU isolada.
Um frame anterior registrou `origin scene=3304`, `front=230`, `badtex=0` e
`badstate=0`; as categorias não permitem dizer se a geometria do stage estava
na lista nem por que não apareceu. A comparação de luta Linux/HLE continua aberta.

## Build ARM do jogo (progresso)

Em `~/cvs2_data/cvs2-m1-arm-gen` (fora do repo) há um
build CMake ARM com `arm-none-eabi-gcc`, `CMAKE_SYSTEM_NAME=Generic`,
`CVS2_MISTER=ON`, `CVS2_RAM_SIZE=0x01000000`, `CVS2_DECOMP=upstream`. O alvo
`dc_game` compilou os 353 objetos do jogo DC (`-march=armv6 -mcpu=arm1136j-s
-mfloat-abi=soft`, `-fwrapv`, `-ffp-contract=off`, sem libc). Dois ajustes de
build foram necessários fora do repo: um header forçado em scratch sem
`<time.h>` (só `struct timespec`/`clock_gettime`) para não conflitar `fd_set` do
`net_game.c`, e um `dirent.h` mínimo para `dc_eng.c`.

Com isso, `ninja dc_gen` executou o `gen_host.py` sobre os objetos ARM reais:
1 símbolo de dados em lugar, 1.874 relocações, 346 estáticos globalizados, 266
palavras em estáticos sem lugar, 67 rotinas não posicionadas, 2 buffers fixos,
12 rotinas stub, 819 palavras mascaradas para RAM. O `isdigit` apareceu como
stub (`net_chat.c`) e foi anotado em `port/data/stub_values.tsv`; a build Zeebo
precisa de um `isdigit` ASCII real (ou remover esse stub) antes da UI de chat.
O alvo ninja `dc.o` ainda para em `cvs2_sys/state_watch.c` por `<sys/mman.h>`
(camada Linux de watch de páginas; não é necessária no jogo Zeebo e precisa
ser excluída/stubada). Porém o link relocável manual com os mesmos `.rsp`
(compilando antes `cvs2_span_begin`/`cvs2_span_end`) funcionou:

- `arm-none-eabi-gcc -r -nostdlib -Wl,-d ... @span_begin.rsp @game_objects.rsp
  @gen_objects.rsp @span_end.rsp` → `gen/dc/all_manual.o` (3,6 MB);
- `objcopy --redefine-syms=host_rename.txt -G dc_program` → `gen/dc/dc_manual.o`;
- `dc_program` presente, 84.651 relocações `R_ARM`, 237 símbolos indefinidos
  (inclui `isdigit`, ainda o stub, e `__aeabi_*` de software float).
- O `host_data.c` ARM gerado tem o mesmo problema dos 266 destinos de código
  já auditados para o build x86-32. `tools/gen_host_brew.py` agora aceita
  `--preserve-code-pointers`: nesse modo, os alvos numéricos dentro dos spans SH-4
  são rebased para `cvs2z_game_ram + offset`, que é o mesmo endereço que o host
  upstream vê ao mapear a imagem em `CVS2_RAM_BASE=0x0C000000` (a imagem carregada
  continua sendo dados; não são símbolos ARM). O modo fail-closed segue o default.
  11 testes passam (inclui o caso preservado).
- `gen/dc-brew/dc_brew.o` foi linkado com 192 stubs fracos, o backend RD/NL e
  `cvs2_rd_gles.c`; as chamadas `nlSprPut` e `nlSpriteLoadTextureOnce` agora
  chegam ao pipeline `RD_FRAME`/GLES. Aquele `.mod` mem16 histórico mediu
  23.851.804 B; o ELF passou `AEEMod_Load` e o gate sem VFP/coproc-10/11.
  O build padrão atual sem `smoke_frame` mede 22.880.236 B.
- O patch local de `cvs2_zeebo_ram_hook.cmake` aplica a arena relocável a
  `dc_game`, `cvs2_lib` e `cvs2_port`, preservando `CVS2_RAM_BASE` numérico para
  `gen_host.py`; `cvs2_adxf_ifile.c` lê ADXF via IFile.
- A janela HLE de 30 s com Start mostrou `GroovePoint Ranking`; sem input, o
  aviso de cartão permanece. `RD_TRANS` agora é ordenado estavelmente far-to-near
  pelo midpoint de 1/w; PUNCH escreve depth. A ordenação básica não corta triângulos
  profundos nem replica os dois passes alpha do `rd_gl1`, então continua um gate visual
  antes de avaliar o combate. A limpeza de framebuffer/GL/NL/RD segue ativa; sem GDFS,
  chamadas `gdFs*` continuam sobre IFile.

## Próximo gate de integração

1. Já aplicado: o hook CMake separa a base de runtime relocável (`cvs2z_game_ram`)
   da base SH-4 numérica usada por `gen_host.py`, para `dc_game`, `cvs2_lib` e
   `cvs2_port`; não alterar o default 32 MiB de NAOMI.
2. `tools/gen_host_brew.py` preserva `HOST_PLACE`/destinos simbólicos e agora
   falha fechado se um destino numérico cai nos spans de código SH-4; não pode
   rebatizar ponteiro de função como ponteiro de dados. Dez testes passam.
   Gerei o output real upstream `dc_gen` em build CMake x86-32 (toolchain Linux,
   `CVS2_RAM_BASE=0x0C000000`, size 16 MiB): 1.874 `HOST_RELOC`, 819 destinos
   numéricos de RAM, 3 defsyms. A auditoria achou 266 destinos numéricos dentro
   dos spans de código (221 alvos distintos): 194 slots (151 alvos únicos)
   coincidem exatamente com inícios em `functions_dc.tsv`; 72 slots (70 alvos
   únicos) não. Nos exatos, os maiores grupos são `tcp_disp.c` 56,
   `shinobi.lib` 32, `sg_mw.lib` 27, `mw_sdnm.c` 24, `ppp.lib` 21 e `cri_adxn.lib` 18.
   Dos 72 não exatos, 10 caem dentro de um intervalo de função e 62 fora dos
   intervalos. `nm_all.rsp` lista 392 objetos (353 do jogo); nenhum dos 194 slots
   exatos encontra a função-alvo entre os símbolos definidos por esses objetos.
   Os 266 slots agrupam-se por rótulo de origem: `at_func` 76, `sygStartBuild` 45,
   `PP_fcstab` 44, `mwg_nm_vtbl` 39, `__0ShinobiVersion` 32, `DspImage` 11,
   `dld_send_timeout` 7, `mdmDdalApi` 5, `mwg_nmlib_vtbl` 3, `_D_ROM` 2 e mais 2
   slots unitários. `tools/audit_host_unplaced.py` cruzou os 266 slots reais com
   `symbols_dc.txt` e os 392 caminhos de `nm_all.rsp`: 12/12 rótulos mapeiam para
   fontes de startup ou `src/dc/lib`, e nenhuma dessas fontes aparece no objeto
   CMake gerado. A inspeção dos consumidores mostra `__0ShinobiVersion` lido por
   `strt2.c`; `at_func`, PPP, modem e MWN vêm de `src/dc/lib`. O CMake omite esses
   módulos/startup, e o `dc_program` entra por `naomi_main`. Isso sustenta a hipótese
   de que são tabelas fora do caminho host, mas não prova que todos os slots sejam
   inertes nem exclui leituras por endereço literal. A Katana
   `katana/shinobi/include/sg_gd.h` (GDFS 1.00) documenta a API pública sem sufixo `G`;
   `_gdFsInitG`/`_gdFsOpenG` aparecem no map do `shinobi.lib`, sem protótipos
   públicos. O `dc_gd.c` implementa a API pública sem `G`; no build Zeebo atual
   ele foi retirado e substituído por `cvs2_ifile_brew.c`/`cvs2_dc_ifile.c`;
   não aliasar os internos sem validar o consumidor/ABI.
   O modo default do conversor rejeita o primeiro code target, `0x0C1F3300` em
   `at=0x0C01002C`; `--preserve-code-pointers` rebasa esse alvo para a imagem na
   arena, mantendo a mesma relação que o host upstream. Um transform/link ARM
   anterior passou apenas sintaxe, mas era semanticamente inválido; não integrar
   esse output. `tools/gen_host_brew.py --preserve-code-pointers` já transforma a
   saída ARM real (ver bullets acima); falta provar a alcançabilidade dos ponteiros
   preservados e auditar as 71 rotinas e os 72 destinos não exatos.
3. O boot e o RD/NL 2D já avançam no HLE; a tela sem input é o aviso de cartão,
   e Start chega a créditos/ADX/GroovePoint Ranking. O split laranja/preto era o
   fundo RD de 3 pontos desenhado como um triângulo enquanto o clear color de teste
   aparecia na metade restante. Corrigido com quad extrapolado, clear preto e reset
   dos caches GL/NL. O backend ordena estavelmente `RD_TRANS` far-to-near pelo
   midpoint de 1/w e PUNCH escreve depth; faltam deep-triangle splitting e two-pass
   alpha. Próximo gate: testar inputs até title/menu e uma luta. A limpeza de
   framebuffer/GL/NL/RD segue ativa; sem GDFS, chamadas `gdFs*` continuam sobre IFile.
4. Medir `.mod` + heap/maior bloco no dispositivo físico. O teste zeebx valida
   fluxo e bounds, não o limite de 32 MiB nem a aceitação do loader físico.
