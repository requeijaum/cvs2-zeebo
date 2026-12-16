# Subsistemas Dreamcast → Zeebo (CvS2)

Estado: análise de arquitetura; a única parte já migrada e exercitada no
HLE é **armazenamento/boot por IFile e o primeiro salto de `dc_program.main` até
`nlWaitVSync`**; o loop de frames/board real ainda não roda e não houve validação
no Zeebo físico. Fontes primárias: `src/`,
`ports/port/`, `ports/CMakeLists.txt`, `docs/study-01-architecture.md`,
`docs/m1-memory-map.md` e os dumps do Zeebo citados em `docs/port-plan.md`.

## Decisão de armazenamento (M0/M1 atual)

O build Zeebo **não compila** `ports/port/dc/dc_gd.c` (GDFS) nem o adaptador
`cvs2_brew_image.c`. O caminho atual é:

1. `ports/port/zeebo/cvs2_pak_brew.c`: lê o índice `CVS2DISC.PAK` em um `IFile`
   do BREW e resolve nome → LBA/tamanho.
2. `ports/port/zeebo/cvs2_ifile_brew.c`: camada direta `IFileMgr`/`IFile`
   (`cvs2_ifile_open/read/seek/size/close`), com fallback para arquivo solto.
3. `ports/port/zeebo/cvs2_dc_ifile.c`: `dc_gd_open`, `dc_gd_read_file` e
   `dc_gd_stop` locais, para o `dc_board.c` upstream continuar sem alterações.

Isso segue o padrão do Sonic Adventure no Zeebo: `IFileMgr`/`IFile` como
backend de leitura, sem a biblioteca GDFS do host. `dc_board.c` continua
carregando `1ST_READ.BIN` em `HOST_RAM(0x0C010000)`; a diferença é que os bytes
vêm de `cvs2_ifile_*`.

Prova HLE após a troca (`cvs2z_m0_mem16.mod`, PAK de 706 arquivos):

- `1ST_READ.BIN`: 2.387.249 B, FNV-1a32 `c8013fd9`.
- `cvs2_ifile_open/read/seek` executados duas vezes (leitura e volta ao início);
  `dc_init` passou e chamou `board_start` stub.
- Chamadas BREW observadas: `IFileMgr::OpenFile`, `IFile::Read`, `IFile::Seek`,
  `IFile::Release`; nenhuma rotina GDFS do upstream foi compilada/ligada.

- `cvs2_gdfs_ifile.c` oferece a superfície ABI `gdFs*` restante para o
  decompilado (`src/system.c`, `dc_adx.c`) sobre `cvs2_ifile_*`/IFile, sem o
  `dc_gd.c` upstream. Probe HLE passou em `gdFsInit/Open/GetFileSize/Seek/Read/Close`.

## Matriz Dreamcast → Zeebo

| Subsistema | No Dreamcast/upstream | Equivalente Zeebo | Estado / gate |
|---|---|---|---|
| Boot/placa | Boot ROM lê `1ST_READ.BIN` em `0x8C010000`; `dc_board.c` mapeia para `HOST_RAM(0x0C010000)`; `dc_init`, `board_start`; `naomi_board.c`/`naomi_host.h` | Applet BREW `AEEModGen`/`AEEAppGen`, timer one-shot, corrotina game, `dc_board.c` | HLE: `dc_program.reloc` e `System_Main` rodam; sem input o aviso de cartão espera. IHID→PDS Start atravessa o aviso; sequência chega a credits/ADX e GroovePoint Ranking em 30 s. Sem fault nos runs de 5/30 s; title/menu/luta/hardware ainda pendentes |
| RAM/memória | 16 MiB de RAM principal DC (`CVS2_RAM_SIZE=0x01000000`); `HOST_RAM`/`RAM_ADRS`; `CHAR_LZ_ADRS` e tabelas `0x0D...` são do ramo arcade | Arena `cvs2z_game_ram` em BSS com `CVS2_RAM_BASE` relocável; módulo completo 23.720.732 B (arena, jogo ARM, RD/NL/GLES, ADXF/IFile) | HLE validou base/limites, sentinelas, `HOST_RELOC` numérico/simbólico e `dc_program.reloc` (1.874 slots); heap físico e maior bloco ainda sem medir |
| Disco/arquivos | GD-ROM → GDFS (`gdFs*`), `dc_image.c` (CHD/GDI/CUE/ISO), `dc_image_pack`; 706 arquivos no PAK | `IFileMgr`/`IFile`; `CVS2DISC.PAK` no armazenamento, índice na RAM, leitura paginada/por setor; saves e config em `udata/` (≤64 KB) | Direto IFile passou no HLE (`1ST_READ.BIN`, FNV `c8013fd9`); GDFS upstream fora do build, ABI `gdFs*` atendida por shim IFile (`cvs2_gdfs_ifile.c`); falta streaming/read-ahead de baixo custo |
| Render/GPU | PVR2/tile; `rd.h`, `rd_gl1.c`, `rd_gl1_tex.c`, `rd_soft.c`; 640×480; blend/depth/alpha test; stencil no PVR2 | Backend GLES 1.0-CM, `RD_FRAME`/`RD_TRI`, CPU decode de ARGB1555/RGB565/ARGB4444/PAL4/PAL8 para RGBA; fundo 3-vértices extrapolado em quad; 640×480, sem stencil/FBO | HLE mostra UI real de aviso/credits e quadro GroovePoint Ranking. O split laranja/preto era o triângulo incompleto do background somado ao clear color de teste; corrigido. Blending/state por `RD_STATE`, PUNCH com depth-write e stable far-to-near de `RD_TRANS` por midpoint 1/w estão ligados. Faltam deep-triangle splitting/two-pass alpha, grupos 3D GPU, offsets/fog/mips; ranking ainda tem artefatos |
| Áudio | AICA + ARM7; `snd_drv.c`/`aica.c`; ADX/ADXT e ADXF em `dc_adx.c`; DSP com 4 objetos codificados no SA1 | Saída BREW via `IMedia`/PCM/`ISound`; referência SA1 usa `IMedia` para música/voz e pool de SFX, sem síntese em tempo real; 4 objetos codificados é limite do DSP | Stubs no probe (`ADXT_Finish`); não integrado; risco de custo soft-float do driver AICA e de atraso/buffer no emulador |
| Entrada | Maple/PDS: `pdInitPeripheral`, `pdGetPeripheral`, `PDS_PERIPHERAL`; botões `PDD_DGT_*`; teclado `pdKbd*` | IHID (`IHID`/`IHIDDevice`) → máscara Maple/PDS; D-pad, Start, quatro faces e ombros mapeados; botão físico 1 respeita a troca de UID Button_1/2 medida no Zeebx | Teste HLE anterior ao fix de pacing: sem input, aviso de cartão aos 15 s; `--keys=2500:start:200` gera UID Start `0x0106c402`, o applet alimenta PDS e sai do aviso. Leitura de eixos e teste físico pendentes; tempos precisam ser refeitos com o timer atual. |
| Save/VMU/config | VMU 128 KB/512 B por bloco via `dc_vmu.c`; `CVS2SAVE.VMS`/`.VMI` no disco; `syCfg*`, `syRtc*`; `cvs2.cfg` | FS BREW no armazenamento do app; `udata/` ≤64 KB para save/config; RTC via `GETJULIANDATE`/`GETTIMESECONDS` | Não implementado no M1; preservar formato/limite de 64 KB e não carregar o PAK inteiro no heap |
| Tempo/cadência | NAOMI/DC timer e VBlank; lógica CvS2 ~59,94 Hz; `nlInitInterruptDC`/`VBlankInIrq` | BREW `ISHELL_SetTimer` one-shot; M0 agora rearma start-to-start usando `GETUPTIMEMS` do applet, período solicitado 28 ms | HLE leve: janelas de 70 timers/70 waits a 28.000–28.028 µs. Na luta: janela `waits=4410`, `avg_period_us=242260`, `work_ms=16913`, discriminados em game=1915, RD submit=14439 e swap=559 ms. `RD submit` mede CPU/submissão, não GPU; lutadores sobrepostos, palco preto/seam. Física e split 59,94 Hz lógico/35 FPS exibidos pendentes. |
| Rede/modem/PPP/TCP/Wi-Fi | `src/dc/lib/{tcp,ppp,dmcast,dclan,cri_adxn,modem}`, `naomi_zip`, modem/VMU; CMake exclui `src/dc/lib` do `dc_program` host | Fora do MVP; não há equivalente ZeeboNet utilizável; desligar `CVS2_NETPLAY`/rede no build Zeebo | Rede e bibliotecas CRI/modem ficam excluídas; não há gate de netplay no MVP |
| Threads/corrotina/estado | `coro_arm.c`, `divzero_arm.c`, `naomi_state.c`, leitores assíncronos (`ctr_stream.c`, `psp_reader.c`, `dc_gd.c` async) | BREW sem POSIX threads no applet; leitura IFile síncrona no M0; corrotina ARM já existe para o `main()` do jogo; estado/rollback depois | M0 não usa threads; se o streaming sincronizar demais, usar lotes/timer, sem presumir `IThread` disponível |
| Imagem/ferramentas host | `dc_image.c`/`dc_image_pack` lê CHD/GDI/CUE/ISO no PC e gera PAK | Host somente para preparar `CVS2DISC.PAK`; no Zeebo nunca montar CHD/imagem, apenas IFile/PAK | PAK atual: `CVS2DISC.PAK` (706 arquivos, 227.690.496 B). Manter imagem original imutável e fora do `.mod` |
| Diagnóstico/log | `host_log`, `DBGPRINTF`, `frame_log`, `prof.h` | `DBGPRINTF`/log serial do zeebx; contadores e gate de VFP; medir instruções/heap/frames | M0 registra heap, IHID, GL, frame e resultado IFile/dc_board no log serial |

## Ordem sugerida para fechar o M1/M2

1. Fechar o contrato `dc_program`: `gen_host_brew.py` usa `--preserve-code-pointers`
   para rebasar os 266 alvos SH-4 como endereços da imagem na arena; ligar
   `dc_program`/`host_data.c` e substituir `board_start` stub; validar o primeiro
   salto em HLE e a alcançabilidade dos ponteiros preservados.
2. A ABI `gdFs*` restante no decompilado já tem `cvs2_gdfs_ifile.c` sobre IFile;
   validar o uso pelo jogo completo (ADX/ADXF e `src/system.c`) e manter
   `dc_gd.c` fora.
3. Implementar backend GLES 1.0-CM de `rd.h` e pool compartilhado; comparar
   frame de referência e medir soft-float.
4. Integrar áudio (AICA/ADX) só depois do boot estável; limitar objetos DSP e
   medir buffer/CPU.
5. Ler heap físico/maior bloco, IHID/Z-Pad e save `udata/` no console; medir Hz
   lógico e mostrado separados.
