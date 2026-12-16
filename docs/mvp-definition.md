# CvS2 Zeebo — definição do MVP e rota de prova

Status: M1 compila e executa `dc_program.main`, RD/NL e o backend GLES no HLE.
A arena DC relocável, IFile/ADXF e o fluxo de input até uma luta 1P vs CPU estão
provados. Corrigi o alpha-test fixo de `glAlphaFuncx` e o build mem16 passou
(`AEEMod_Load` offset 0; zero VFP). O render normal deixa o cenário preto.
O build experimental com clip-W/guard band traz cor às duas metades, mas deixa
faixa central preta e distorção. O teste com mapa `rd_gl1`-style também alcançou
HUD de luta, mas terminou com fundo gold/black sem arte reconhecível; as
seleções de personagem/estágio mudaram, então não há A/B visual conclusivo.
Perspectiva/UV/depth seguem hipótese prioritária, sem solução validada.
No build pós-fix, um run HLE de 215 s chegou a combate Ryu vs. Rolento com HUD
e “First Attack”; os lutadores se sobrepõem no centro, o palco 3D está ausente e
há seam vertical. Não houve partida completa, áudio do jogo ou validação física.
O perfil de 70 callbacks na luta registrou `avg_period_us=242260` e
`rd_submit_ms=14439` de `work_ms=16913`; o tempo inclui submissão CPU e não mede
GPU isoladamente. Ver `m1-memory-map.md` e `todo.md`.
Branch: `zeebo-port` neste fork; remoto `upstream` do Git aponta para
`gibletto/cvs2-naomi-dc`; SDK oficial BREW/Zeebo, não ZSDK.
Dados grandes e builds: `~/cvs2_data/`.

Fato primário de memória: o `ZeeboDeveloperGuide0.97.md` §5.1 diz que o heap
BREW é limitado a 32 MB, que menos fica disponível para o jogo, e que o binário
é carregado inteiro no heap antes do start (linhas 791–798). O 32 MB não é
inferido dos projetos. A nota de 35 FPS está em §11.9, linhas 3497–3510. O valor
80 MB em `zeebo_weird_os` é do mapa de memória no caminho Linux, não substitui os
160 MB físicos do console nem o limite do heap BREW. As notas do SA1/CvS2 citam
~30,4–30,5 MiB livres após a suspensão da Z-Wheel; o log cru dessa medição não
foi localizado, então é provisório até medir de novo.

M0 executado: `ports/port/zeebo/` gera um applet de clear pelo SDK oficial. O
`.mod`/`.mif` padrão atual (46.348/60 B) foi validado no zeebx e em
`ZEEBX_CONSOLE_GL=1`; o IHID virtual enumerou 18 botões e entregou os eventos.
A variante BSS16MiB mapeou `0x0C000000`, `0x0C010000` e `0x0CFFFFFF` pelos
macros reais `HOST_RAM`/`RAM_ADRS` do upstream, com `CVS2_RAM_BASE` relocável.
Bounds, sentinelas, `HOST_RELOC` numérico/simbólico e `--defsym` relativo à
arena passaram no HLE. `dc_board.c` upstream compila sem alterações; o
armazenamento agora é `cvs2_ifile_brew.c`/`cvs2_dc_ifile.c` (IFileMgr/IFile
direto), com `dc_gd.c`/GDFS e `cvs2_brew_image.c` fora do build mem16. O
`dc_init` leu `1ST_READ.BIN` pelo PAK (2.387.249 B, FNV `c8013fd9`) e o probe
direto IFile passou leitura/seek. `board_start` ainda é stub.
`tools/gen_host_brew.py` tem 11 testes. O modo default segue fail-closed para
alvos numéricos em spans de código SH-4; `--preserve-code-pointers` rebasa esses
alvos para `cvs2z_game_ram + offset`, que é o mesmo valor relativo à imagem que o
host upstream vê ao mapear a imagem em `0x0C000000` (não são símbolos ARM).
O output upstream `dc_gen` ARM foi transformado nesse modo (1.874 `HOST_RELOC`,
819 alvos RAM numéricos, 3 defsyms), compilou para `host_data.o` ARM e relinkou em
`dc_brew.o` (3,69 MB, 87.344 relocações `R_ARM`, 238 indefinidos; só
`cvs2z_game_ram` entrou novo). O hook CMake também aplica a base relocável a
`cvs2_lib`/`cvs2_port`, preservando a base numérica para `gen_host.py`. A frente
Zeebo liga RD/NL, RD_TRI e `cvs2_rd_gles`; ADXF usa IFile. O backend desenha a
UI de aviso/credits; a entrada IHID→PDS entrega Start e o HLE avança até
GroovePoint Ranking em 30 s. Corrigi o antigo split preto/laranja do
`RD_FRAME.background` extrapolando o quarto canto; o preto atual é o cenário da
luta, ainda não corrigido. Uma sequência scripted Start/B1 navega MODE SELECT,
Groove/Character Select e inicia 1P vs CPU. O `.mod` mem16 do build HLE atual
sem smoke mede 22.880.236 B, 0 VFP; `mem16-smoke` mantém o teste visual opcional
e mede 23.853.932 B. O HUD/portraits têm artefatos e ainda não há luta completa;
deep-triangle splitting/two-pass alpha, áudio de luta e hardware seguem pendentes.

## Decisão de produto proposta

O MVP não é um cubo de teste nem um menu estático. É um **vertical slice
jogável do CvS2 Dreamcast**:

- applet BREW `.mod` carregado e executado pelo pipeline oficial;
- versão Dreamcast JP (o port já parte de `dc_program`; nada de suporte Arcade,
  GDL/PIC, test program ou NAOMI como seleção alternativa no MVP);
- caminho normal até uma luta local 1P vs CPU, com navegação nos menus/select;
- seis ataques + direcional mapeados; dois jogadores locais podem ser habilitados
  se o mapeamento do Z-Pad for validado sem macros;
- saída 640×480 no display do Zeebo via GLES realmente disponível;
- som de luta e música do jogo, emitidos pelo caminho BREW;
- um combate completo termina sem travar; sequência repetível por input script;
- funcionamento validado no zeebx e, como critério final de MVP, num Zeebo físico.

Ficam fora do MVP: NAOMI/arcade, netplay, placa de serviço, outros modos
secundários, VMU/save persistente (usar unlock-all / opções de teste se o port
já permitir, sem criar um sistema novo), polimento da frente e recursos não
necessários para a luta. Não se corta a lógica nem o conteúdo da versão DC. A
tradução ATEAM pode ser o primeiro disco de ensaio, mas a imagem não é
redistribuída.

Um `.mod` que só inicializa EGL, mostra “hello” e lê botões é apenas o **gate de
plataforma M0**, não o MVP do jogo.

## Por que a versão DC e por que ainda não é “só compilar”

- O upstream compila o mesmo jogo como quatro programas (`arc`, `test`, `us`,
  `dc`); `cvs2dc` é a rota já usada pelo PSP por causa do orçamento de memória.
  O binário Dreamcast do original mede 2.387.249 B, mas isso não é o tamanho do
  `.mod`: o host C, bibliotecas, BSS, render, som e alocadores também entram na
  conta (`docs/README-upstream.md`, `ports/CMakeLists.txt`, `ports/PSP.md`).
- **Módulo e RAM**: o `elf2mod` pode materializar `.bss` como zeros no arquivo
  (ver medições nos ports SA1/Mania). Portanto, uma arena `.bss` de 16 MiB
  aumenta o tamanho do módulo e o heap ocupado pelo módulo; não conte esse
  mesmo backing store duas vezes como “BSS + heap RAM”. Ainda é preciso medir o
  tamanho efetivo do módulo/maior bloco no dispositivo e decidir entre arena
  estática e `MALLOC` em runtime.
- 3DS e PSP reservam a RAM do jogo em endereço fixo via `svcControlMemory` /
  APIs do kernel (`ctr/main_3ds.c`, `psp/psp_mem.c`). A frente padrão também usa
  `VirtualAlloc`/`mmap` (`naomi_board.c`). BREW não oferece aqui o mesmo modelo
  demonstrado. A RAM DC de 16 MiB precisa de uma representação explícita no
  processo BREW (por exemplo arena estática `.bss` + base host dinâmica, ou
  rebase equivalente ao `zdc_ram` do SA1); escolher isso sem spike é o risco
  #1 de arquitetura.
- O renderer oficial da CvS2 entrega listas `RD_TRI` de 640×480; `ctr_render.c`
  usa shaders PICA e não transfere. O port já tem `rd_gl1.c` como renderer GL
  fixo, mas a implementação precisa ser reduzida/ajustada para GLES 1.0-CM e
  extensões observadas no Zeebo. Sem VFP, não se presume que `rd_soft.c` rode a
  tempo real.
- O guia oficial do Zeebo 0.97 diz na seção “Known Issues” para manter a taxa
  do jogo em 35 FPS para evitar flicker (linhas 3497–3510). Isso precisa ser
  reconciliado com a lógica CvS2 de ~59,94 Hz, timer BREW e a atualização do
  vídeo antes de declarar “60 fps” ou desacelerar a lógica. Relatar sempre
  **Hz lógico e Hz mostrado separadamente**; a frequência e a cadência final
  dependem de validação física.

## Fases de MVP — gates objetivos

### M0 — contrato BREW e orçamento (prova curta, não jogo)

- Build a partir do SDK oficial: ARM EABI → linker script oficial `elf2mod.x`
  → `.mod` por `wine elf2mod.exe` → `.mif` próprio, com `AEEModGen.c`,
  `AEEAppGen.c`, `EGL_1x.c`, `GLES_1x.c`, `GLES_ext.c` do vendor.
- applet inicia, abre EGL uma vez, cria superfície 640×480, limpa a tela, faz
  swap, enumera IHID, poll eventos de botão e recebe `EVT_KEY` como fallback.
- Medir `GETRAMFREE` antes/depois de carregar, tamanho do `.mod`/BSS e maior
  bloco; repetir no Zeebo (o zeebx serve para fluxo/regressão, não para o teto
  real de memória/driver). Registrar callbacks `ISHELL_OnLowRAM` e
  `ISHELL_OnLowRAMCritical` para liberar caches sob pressão, sem depender deles
  para caber no orçamento inicial.
- Objdump sem instruções VFP; respeitar `EVT_APP_SUSPEND/RESUME` para soltar e
  reabrir IHID/EGL conforme necessário.

### M1 — renderer e mapa de memória (go/no-go cedo)

- Alteração mínima de CMake/build para só `dc_program`, `cvs2dc`, arm-none-eabi,
  `-march=armv6 -mcpu=arm1136j-s -mfloat-abi=soft`, `-fno-short-enums`,
  `port/data/arm_u32.tsv`, `coro_arm.c` e `divzero_arm.c`. Desligar netplay,
  OSC, ROM arcade, test/us/arc programs, trace/profile e módulos não usados.
- Implementar/medir um backing store para `CVS2_RAM_SIZE=0x01000000` sem assumir
  endereço virtual fixo. O M0 mem16 prova em HLE base+offset, bounds e leitura de
  `1ST_READ.BIN` por `IFileMgr` (2.387.249 B, FNV-1a32 `c8013fd9`). Ainda falta
  ligar a arena ao `CVS2_RAM_BASE`/`gen_host.py`/`host_reloc` e ao `dc_board` real;
  depois testar persistência em suspend/resume/reset e os buffers de boot.
  Evidências completas em `docs/m1-memory-map.md`.
- Testar `RD_SHARED_POOL` reduzido: upstream ativa o pool compartilhado só para
  3DS/PSP; deve virar flag explícita Zeebo. Medir `.bss` do jogo e pico de listas.
- Desenhar um frame RD conhecido com GLES1.0: paletas/PVR, textura 565/1555/
  4444, blend, alpha test, depth 16 bit, state changes. Renderizar em ordem de
  lista; sem FBO/stencil presumidos. Comparar pixels com frame de referência x86.
- O projeto `zeebx-emu-copytex` implementa `ZEEBX_CONSOLE_GL=1` para imitar
  GLES10-only/depth16, e `ZEEBX_GPU=0` seleciona o rasterizador CPU para capturar
  quadros. O checkout está na branch `feat/console-gl-parity-dev`, com dois
  arquivos CLI modificados e sem build feito nesta pesquisa; tratar como
  referência read-only até auditar o binário usado.
- O zeebx padrão não impõe o teto BREW do console: usa heap de guest maior; ele
  verifica boot, ABI e regressões gráficas, não o orçamento final de memória,
  clocks, desempenho de driver ou áudio físico.
- Gate M1: módulo real cabe com RAM DC + heap de host; e frame não-preto e
  reconhecível em hardware. Se falha, parar e refazer arena/renderer antes de
  ligar o jogo completo.

### M2 — boot do jogo e armazenamento DC

- Feito: o host `dc_image_pack` gerou o PAK de teste ATEAM (706 arquivos) e um
  PAK separado do CHD JP original (788 arquivos; SHA-256
  `ef21a5755703588e799732614f3a19265ee3d7b706068e27fd4d78459a3f47c4`). O M1 usa
  `cvs2_ifile_brew.c`/`cvs2_dc_ifile.c` e o shim ABI `gdFs*` sobre IFile, sem
  `dc_gd.c`/GDFS upstream. O `dc_program.reloc` passa (1.874 slots) e o HLE
  percorre MODE SELECT/Character Select até combate 1P vs CPU.
- Corrigi o índice do PAK: a tabela estava em `cvs2z_game_ram+0x00800000`, dentro
  da arena que o jogo reutiliza; agora é um buffer estático de 128 KiB fora dela.
  O A/B eliminou misses repetidos de `DM12TEX.BIN`/`DC10POL.BIN` e o retorno
  `syBtExit`. A capacidade cobre 1.024 entradas (788 no PAK JP).
- O PAK JP passa o probe com `1ST_READ.BIN` FNV `ce1c76a7`; o ATEAM mantém
  `c8013fd9`. No JP, `DC10POL.BIN` (12.096 B) e `DC10TEX.BIN` (42.180 B) abrem e
  leem até EOF; mesmo assim o cenário de luta continua preto. Não houve combate
  completo, áudio ou teste físico. Aquele build histórico mediu 23.851.804 B,
  0 VFP; o M1 padrão atual sem `smoke_frame` mede 22.880.236 B.
- Um build CMake ARM já compilou os 353 objetos `dc_game` e rodou `gen_host.py`
  (1.874 relocações, 266 palavras sem lugar, 12 stubs); o link relocável manual
  gerou `all_manual.o`/`dc_manual.o` (3,6 MB, `dc_program` presente, 84.651
  relocações `R_ARM`, 237 indefinidos), ainda com stub `isdigit` e os 266
  ponteiros de código a classificar. O alvo ninja `dc.o` para em
  `cvs2_sys/state_watch.c` (`sys/mman.h`, camada Linux excluir/stubar no Zeebo).
  Matriz de subsistemas DC→Zeebo em `docs/subsystems-dc-zeebo.md`.
- A extração do CHD para CUE/BIN existe; reconstruir um `.gdi` e validar todos os
  LBAs fica pendente para o inventário/uso separado. Catalogar assets por
  família/header e ligar os ficheiros às tabelas `src/system.c`/`dc_gd.c`; os
  grandes containers continuam em armazenamento, não residentes no heap.
- Inicializar o `dc_program`, arquivos/patch ATEAM e callbacks essenciais;
  alimentar as mesmas listas de render do port original. Tratar alocação
  esgotada como erro explícito, cache de disco reduzível.
- Gate: boot, warning/cartão, logos, título e navegação. Guardar logs e BMPs no
  SSD, não no repo nem no cartão cheio.

### M3 — luta jogável e áudio

- Mapear D-pad + 6 ações do jogo pelo IHID; testar ambos lados e Start, sem
  duplicação por AVK + IHID. Configurável depois, não requisito para provar.
- Backend BREW de áudio: a prova-of-life M0 funciona em HLE por `MMD_BUFFER`; isso não fecha a integração do jogo nem confirma hardware. Não assumir ainda que AICA por software cabe no ARM11:
  - No build mem16 atual, `cvs2_game_stubs.c` fornece stubs fracos de `ADXT_*`; `cvs2_adxf_ifile.c` faz I/O de setores via IFile, mas não decodifica nem toca áudio. A lista do Makefile não liga AICA nem `IMedia`.
  - O Developer Guide 0.97 §9 documenta MIDI, IMA ADPCM, PCM e MP3: até quatro objetos MIDI e quatro codificados simultaneamente; MP3 usa apenas o decoder 1 e requer gestão de recursos quando combinado com outros formatos.
  - Os probes M0 test-only foram construídos pelo SDK oficial (`make audio-probe audio-probe-adpcm audio-probe-adpcm-buffer audio-probe-pcm audio-probe-pcm-fullpath audio-probe-pcm-buffer audio-probe-midi-buffer audio-probe-midi-pak`, ClassID privado `0x0BE07C53`); todos passaram `AEEMod_Load` em 0 e zero VFP. O build M0 padrão, sem a flag, também passou.
  - Com `MMD_FILE_NAME`, MIDI, IMA-WAV e PCM de teste retornaram `SetMediaData/Play = 0`, mas o HLE gerou silêncio (`-91 dB`). Com `MMD_BUFFER`, IFileMgr leu `TONE.WAV` (88.278 B), `TONE_ADPCM.WAV` (22.622 B) e `BGM.MID` (45.986 B); `AEECLSID_MEDIAPCM` tocou o tom com pico 0,125, `AEECLSID_MEDIAADPCM` com pico 0,128 e `AEECLSID_MEDIAMIDI` sintetizou o MIDI com pico 0,608 no `~/projects/zeebx-emu-copytex/target/release/zeebx`. O PCM/IMA tocaram por 2 s e depois ficaram em -91 dB.
  - O novo `audio-probe-midi-pak` leu `DPWWW/BGM.MID` (45.986 B) do `CVS2DISC.PAK` via leitor PAK/IFile e tocou via `MMD_BUFFER`: 8 s, mean −26,2 dB, peak −6,1 dB. Isso valida PAK→IFile→buffer→IMedia no HLE, não a música da luta (`ADX_ST00.BIN`), o mix do jogo nem o console. `DPWWW/BGM.MID` é conteúdo de navegador/menu; eventos/ADX de luta ainda não foram integrados.
- Medir CPU, underruns e latência somente depois de integrar áudio do jogo. O silenciamento temporário ajuda diagnóstico, mas não fecha a aceitação do MVP jogável.
- Gate: um teste determinístico atravessa seleção → luta → vitória/fim, com
  botões respondendo e som contínuo; registrar lógica/frame, displayed fps,
  instruções/tempo, heap e underruns.

### M4 — validação física / freeze

- Pelo menos uma luta completa em console, 10 minutos sem crash, aquecimento,
  perda de input ou som cortado; conferir suspend/resume, carga de disco e save
  desligado.
- FPS: demonstrar taxa de lógica original e cadência de saída compatível com
  guia/vídeo do Zeebo; não declarar 60 Hz mostrado até medir.
- Só então congelar o pacote BREW `.mod`+`.mif` e recursos no layout exigido
  pelo método homebrew já autorizado no console; registrar SHA256, flags, SDK e
  CHD de teste. Sem commit/push/publicação sem pedido explícito.

## Fontes locais estudadas / regra de reutilização

- CvS2 source/ports: `docs/README-upstream.md`, `ports/README.md`, `ports/3DS.md`,
  `ports/PSP.md`, `ports/port/ctr/main_3ds.c`, `ctr_render.c`, `ctr_audio.c`,
  `ctr_stream.c`, `ctr_rom.c`, `psp_mem.c`, `render/rd.h`, `rd_list.h`,
  `render/rd_gl1.c`, `rd_gl1_tex.c`, `naomi/naomi_board.c`, `dc/` e `CMakeLists.txt`.
- Zeebo SDK/hardware: `~/projects/zeebo_demoscene/vendor/`, Dev Guide 0.97 em
  `~/projects/zeebo-emulator/research/docs/sdk-extract/`, dumps físicos em
  `~/projects/sonic-adventure-zeebo/ports/zeebo/docs/zeebo-gl-extensions-dump-*-hardwarelandia.txt`.
- Ports consultados: `~/projects/sonic-adventure-zeebo/ports/zeebo/` (BREW
  applet, EGL, timer, arena/rebase, audio/input), `~/projects/daytona-usa-zeebo/port/`
  (paginação de ROM, soft-float ARM11, frame skip sem alterar lógica),
  `~/projects/sa1-zeebo/`, `~/projects/crazytaxi-zeebo/` e
  `~/projects/sonic-adventure-2-zeebo/` conforme inventário e leitura em paralelo.
  O skill `rsdk-engine-zeebo-port` resume o `sonic-mania-zeebo`, mas a árvore
  está no Ryzen e não foi re-lida nesta pesquisa.
- Estudos do ecossistema `~/projects/zeeb*`: `zeebo-emulator` (Dev Guide,
  ABI/formato e mapa do hardware), `zeebx-emu` + `zeebx-emu-copytex` (HLE e
  divergências do emulador), `zeebulator-upstream`, `zeebo-lab`, `zeebo-wiki`,
  `zeebo_demoscene`, `zeebo-more-controllers`, `zeebo-betterzwheel`,
  `zeebo_weird_os`, `zeebo-lle` e `zeebo-dynarmic-bringup`. O conteúdo foi
  triado por docs/código relevantes; não foi feita leitura byte-a-byte de todos
  os dumps, imagens, bases e binários multi-GB.
- `zeebo-pendrive` foi usado só como referência de layout de pacote; os projetos
  `zeebo-61u.key-crack` e `zeebo-exploit-z2shell` foram identificados como
  pesquisa de segurança/boot e não entram no projeto CvS2. Nenhum mecanismo de
  bypass ou exploração foi estudado/implementado. `zeebo-lle-audit-f7dea3a`
  é um snapshot separado de auditoria LLE, fora do caminho do applet.
- A árvore de `sonic-mania-zeebo` está no Ryzen e não foi re-lida nesta pesquisa;
  o skill `rsdk-engine-zeebo-port` resume o port (referência auxiliar, não fonte
  primária). `sa1-zeebo` é repositório anterior, enquanto o código canônico do
  applet está em `sonic-adventure-zeebo`.
- Esses projetos informam decisões/contratos e padrões; não copiar código. A
  decomp CvS2 neste repositório é AGPL-3.0. O status das pastas de referência pode
  estar dirty por outros trabalhos; não os alterar.

## Gaps que bloqueiam estimativa de prazo

1. Mapa fixo da RAM DC para heap BREW e tamanho real do BSS/program overlays.
2. Compatibilidade e velocidade do `rd_gl1` mínimo com GL físico (GLES1.0 core /
   extensões), especialmente ordenação de profundidade com 16 bits.
3. Custo soft-float do jogo e do `nl_*` no ARM11 528 MHz; zeebx não modela ciclos
   do hardware precisamente.
4. Caminho de áudio BREW do jogo em execução, não só uma demo PCM.
5. Política 35 fps do Developer Guide versus 59.94 lógica do DC.
6. **Execução física**: converter para `.mod` e ter um `.mif` não garante que o
   console aceite/carregue o applet. O gate M0 no aparelho depende do método
   homebrew já autorizado e disponível no console; não pressupor nem desenvolver
   um caminho alternativo de assinatura/loader durante o port.

Resolver 1–2 primeiro; sem isso uma data de “MVP” seria chute.
