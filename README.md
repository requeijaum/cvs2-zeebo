# cvs2-zeebo

Port de **Capcom vs. SNK 2 Dreamcast** para o **Zeebo** (MSM7201A, ARM1136J-S @ 528 MHz, BREW 4.0.2; GLES 1.0-CM core e extensões do aparelho).

Base: decompilação byte-matching de `gibletto/cvs2-naomi-dc` (AGPL-3.0),
neste fork na branch `zeebo-port` (o remoto `upstream` do Git continua sendo
`gibletto/cvs2-naomi-dc`; o README original está preservado em
`docs/README-upstream.md`). A decomp já traz camadas de port para
PC/Linux (SDL/GL/GPU), 3DS (ARM11, PICA200), PSP (MIPS, GE) e MiSTer (ARM32
Linux, OpenGL 1). O port Zeebo acrescenta uma frente BREW e backend de render;
não é um emulador.

## Estado

- Brief original (chat Qwen que originou o projeto): conversa pessoal, não
  versionada no repositório.
- Plano/viabilidade com fatos verificados: `docs/port-plan.md`
- **Toolchain decidida: SDK oficial BREW/Zeebo** (`~/projects/zeebo_demoscene/vendor`),
  mesmo pipeline do `sonic-adventure-zeebo` (arm-none-eabi-gcc → `elf2mod` via
  wine → `.mod`/`.mif`). ZSDK descartada.
- **M0 `.mod` oficial BREW compilado e exercitado no zeebx**: `ports/port/zeebo/`.
  Classe `0x0BE07C52`, `.mod` 46.348 B (build atual), `AEEMod_Load` em 0 e zero instruções
  VFP/coproc 10/11. `ZEEBX_CONSOLE_GL=1` limpou 640×480 em GLES 1.0-CM e o
  IHID virtual entregou os eventos injetados. A variante BSS16MiB de uma build
  histórica mediu 23.851.804 B; no estado atual o M1 padrão sem smoke mede
  22.880.236 B, e o teste opcional `mem16-smoke` mede 23.853.932 B.
  O M1 passou `HOST_RAM`/`RAM_ADRS` reais do upstream, com base
  `CVS2_RAM_BASE` relocável e bounds, `host_reloc` numérico e tabela
  `HOST_RELOC` simbólica. O link `--defsym` para `cvs2z_game_ram+offset` passou
  em HLE. O build mem16 compila `dc_board.c` upstream sem alterações, mas
  **sem o GDFS upstream**: `cvs2_ifile_brew.c` usa `IFileMgr`/`IFile` direto
  (PAK + handles de leitura/seek), `cvs2_dc_ifile.c` fornece `dc_gd_*`, e
  `cvs2_gdfs_ifile.c` oferece a superfície ABI `gdFs*` que o decompilado ainda
  chama, toda sobre o mesmo IFile; `dc_gd.c`/`cvs2_brew_image.c` ficaram fora.
  `dc_init` leu `1ST_READ.BIN` (2.387.249 B, FNV `c8013fd9`), o probe direto
  IFile e o shim ABI passaram.
  `tools/gen_host_brew.py` tem 11 testes; o modo default segue fail-closed para os
  266 alvos em spans de código SH-4, e `--preserve-code-pointers` rebasa esses
  alvos para `cvs2z_game_ram + offset` (mesma semântica do host upstream, que
  mapeia a imagem em `0x0C000000`). Sobre a saída ARM real, a transformação gerou
  1.874 slots (819 alvos RAM numéricos) e 3 defsyms; `host_data.o` ARM compilou e
  o relink `dc_brew.o` tem 3,69 MB, 87.344 relocações `R_ARM` e 238 indefinidos
  (só `cvs2z_game_ram` entrou novo). O hook `cvs2_zeebo_ram_hook.cmake` aplica
  `HOST_RAM_BASE=cvs2z_game_ram` a `dc_game`, `cvs2_lib` e `cvs2_port`, preservando
  o base numérico para `gen_host.py`; ADXF usa IFile (`cvs2_adxf_ifile.c`). O applet
  liga `nl_*`, `rd.c` e `cvs2_rd_gles.c`; `cvs2_zeebo_maple.c` traduz IHID para
  `PDS_PERIPHERAL`. Corrigi o fundo: `RD_FRAME.background` são três pontos de um
  plano de tela, não um triângulo; o backend agora extrapola o quarto canto e
  desenha dois triângulos. O clear fixo preto e o reset dos caches GL/NL removem
  o antigo split preto/laranja (era metade do clear laranja exposta, não textura).
  O build M1 padrão sem `cvs2_gles_smoke.o` mede 22.880.236 B; o alvo
  `mem16-smoke` mantém o teste visual separado e mede 23.853.932 B
  (economia medida no padrão: 973.696 B). Ambos passaram `AEEMod_Load` em 0
  e zero VFP. Uma build guard-clip pré-correção de pacing alcançou luta com HUD
  aos 205 s, mas manteve faixa central preta e palco deformado. Outra build
  experimental `rd_gl1`-style, também pré-correção, chegou ao HUD, mas deixou
  o fundo em metades gold/black. As seleções de luta ainda variam. Uma captura
  Linux↔HLE do frame 253 de créditos coincidiu em 295.012/307.200 pixels RGB;
  não é validação de combate nem comparação de contadores `RD_FRAME`. O timer M1
  agora rearma start-to-start: HLE mediu janelas leves de 70 timers/70 game
  waits a ~28 ms; 10 s virtuais deram 355 timers/356 swaps. Na luta, um bloco
  de 70 callbacks teve `avg_period_us=242260`; `rd_submit_ms=14439` de
  `work_ms=16913` (85,37%), enquanto game=1915 ms e swap=559 ms. Isso mede
  execução/submissão CPU no HLE, não tempo exclusivo de GPU. Cadência física e
  relação 59,94 Hz lógico/35 FPS exibidos continuam sem validação. O alpha-test GLES foi
  corrigido para 0.5 em 16.16. Isto não é release. O PAK index fica em 128 KiB
  de BSS fora da arena e os PAKs ATEAM/JP foram testados separados (DC10POL/TEX
  lidos completos no JP). A correção do índice eliminou os misses repetidos de
  `DM12TEX.BIN`/`DC10POL.BIN` e `syBtExit`. `RD_TRANS` tem ordenação básica
  far-to-near; deep-triangle splitting/two-pass alpha e grupos 3D GPU seguem
  incompletos. Não houve luta completa nem áudio do jogo integrado (o teste
  PAK/MMD_BUFFER foi apenas prova de mídia MIDI); falta validação física.
- Matriz de subsistemas Dreamcast → Zeebo: `docs/subsystems-dc-zeebo.md`.
- Mapa inicial dos projetos `~/projects/zeeb*`: `docs/study-03-zeebo-workspace.md`
  (levantamento parcial).
- Lições do port SA1→Zeebo aplicáveis ao CvS2 (pacing, áudio MP3/IMA, GL
  state cache, overlays, gates e checklist físico):
  `docs/study-04-sa1-zeebo-lessons.md`.
- Auditoria do PS2 USA e proveniência de toolchains: SHC 5.1R08 para NAOMI/DC,
  bibliotecas R01/R28 e CodeWarrior PS2 ainda não identificado exatamente:
  `docs/study-05-ps2-symbol-reference.md`.
- MVP e próximos gates: `docs/mvp-definition.md`; arquitetura: `docs/port-plan.md`.
- Fila acionável de tarefas: `todo.md`; plano por fases e gates: `roadmap.md`.
- Estrutura do repositório, `.gitignore` e cuidados para publicação:
  `docs/repo-layout.md`.
- Nenhuma luta completa foi executada. Um run pós-pacing de 215 s com `--keys`
  chegou ao combate Ryu vs. Rolento e ao banner First Attack. Os lutadores ficam
  sobrepostos perto do centro; o palco 3D não aparece e há uma seam vertical.
  Captura: `$CVS2_DATA/cvs2-m0-pacing-profile-215s.bmp`. Logs indicam triângulos
  `RD_SCENE`, mas ainda não isolam o stage. Faltam corrigir o render, completar
  uma luta, integrar áudio e validar no hardware físico.

## Árvore

    ports/port/zeebo/  applet M0 e frente do port Zeebo (código novo)
    ports/, src/, ...  decomp + ports upstream (base AGPL-3.0)
    docs/              estudo, plano, MVP, dados/refrun e docs do port
    docs/README-upstream.md    README original do decomp
    docs/data-and-refrun.md    CHDs, port Linux 0.9.7 de referência, comandos headless
    docs/study-01-architecture.md  arquitetura do upstream e molde do port Zeebo
    docs/study-02-3ds-port.md      port 3DS (ARM11): o que se reaproveita e o que não
    docs/mvp-definition.md         definição jogável do MVP, fases e gates
    docs/assets-analysis.md        extração CHD e inventário inicial de assets
    docs/m1-memory-map.md          prova HLE de base+offset e pendências da RAM DC
    docs/subsystems-dc-zeebo.md    análise e equivalência de subsistemas DC → Zeebo
    docs/study-04-sa1-zeebo-lessons.md  padrões e gates do port SA1 usados como referência
    docs/study-05-ps2-symbol-reference.md  auditoria local do ELF USA e limites de uso
    todo.md, roadmap.md            fila de tarefas e plano por fases

## Regra de memória

O Developer Guide 0.97 limita o heap BREW por applet a **32 MiB** e diz que o
`.mod` é carregado nesse heap antes de iniciar. O console tem 160 MiB físicos,
mas o app não pode orçar os 160 MiB como disponíveis. O MVP é só Dreamcast
(`CVS2_RAM_SIZE=0x01000000`, RAM de jogo 16 MiB); a frente Zeebo ainda precisa
provar como esse backing store cabe/é endereçado no heap real. A versão arcade
necessita 32 MiB de RAM própria e fica fora do MVP.

## Licença

O código deste repositório é derivado do decomp `gibletto/cvs2-naomi-dc`, sob
AGPL-3.0 (`LICENSE`). O port Zeebo e a documentação local seguem essa
licença; ver `docs/repo-layout.md` para a organização do fork e do branch
`zeebo-port`.
