# CvS2 Zeebo — TODO

Síntese das análises críticas e das lições do port SA1→Zeebo
(`docs/study-04-sa1-zeebo-lessons.md`). Este arquivo é a fila de trabalho
acionável; o plano por fases está em `roadmap.md`.

Legenda de prioridade:
- P0: destrava o MVP ou evita retrabalho grave
- P1: necessário para o vertical slice / qualidade mínima
- P2: importante depois do vertical slice
- P3: polimento / fora do MVP inicial

## Estado atual (resumo honesto)

- [x] M0 BREW/EGL/GLES/IHID e M1 com arena DC de 16 MiB, PAK/IFile, ADXF e
  IHID→PDS funcionam no HLE.
- [x] O jogo chega ao HUD/banner FIGHT via script Start/B1 (~205 s), sem
  fault, sob `zeebx`.
- [ ] Cena de luta visualmente correta: o palco fica preto ou distorcido.
- [ ] Luta completa do início ao fim sem travar.
- [ ] Áudio do jogo integrado (música e SFX) e verificado por captura.
- [ ] Validação no Zeebo físico (heap, GLES, input, cadência).
- [ ] Build/artefato release reprodutível.
- Fatos de tamanho: `.mod` 23.853.932 B; ELF `.text` 1.895.932 B,
  `.rodata` 139.208 B, `.data` 240.984 B, `.bss` 21.559.536 B
  (16 MiB de arena + ~4,78 MB de BSS extra). Contra 32 MiB de heap teórico,
  restam ~9,7 MB.

## P0 — Destravar e medir

- [ ] P0-1. Cena determinística A/B
  - [ ] Fixar clock/RTC no build Zeebo com o mesmo valor que o Linux aceita
    em `CVS2_CLOCK` (hoje `syRtcGetDate`/`syRtcInit` são stubs fracos que
    devolvem 0).
  - [ ] Trocar input por tempo de parede por input indexado ao frame lógico,
    no estilo `CVS2_PRESS`.
  - [ ] Gerar uma captura de referência no port Linux 0.9.7 para um frame N
    fixo usando `CVS2_FRAMES`/`CVS2_CLOCK`/`CVS2_PRESS`/`CVS2_SHOT`/
    `CVS2_FREEPLAY`/`CVS2_UNLOCK`/`CVS2_COUNTRY`, e opcionalmente
    `CVS2_WAV` para o áudio de referência da mesma rota (comandos headless
    em `docs/data-and-refrun.md`).
  - [ ] Repetir a mesma cena/script no HLE e comparar quadro e contadores
    de `RD_FRAME` contra a referência.
  - Critério de pronto: duas execuções no HLE chegam ao mesmo palco,
    personagens e frame; a troca de um parâmetro do renderer produz diff
    atribuível, não uma cena nova.

- [ ] P0-2. Pacing e telemetria de quadro
  - [ ] Confirmar quantos `nlWaitVSync`/passos o jogo consome por quadro
    (`game_probe_frame`) antes de mudar o período.
  - [ ] Corrigir o agendador: hoje `m0_schedule(28 ms)` é chamado no fim do
    callback; o período precisa contar do início do tique (o SA1 já provou
    que rearmar no fim soma trabalho + período).
  - [ ] Usar acumulador de fração para ~60 Hz (16,17,17,16 ms) se a lógica
    do CvS2 pedir um passo por quadro; registrar Hz lógico e Hz apresentado
    separadamente.
  - [ ] Adicionar telemetria a cada ~2 s: ms de jogo, ms de GL, ms de swap,
    quadros na janela, período médio pedido do timer e tiques; usar timer
    próprio do applet (`GETUPTIMEMS` retorna 0 no `.mod`).
  - Critério de pronto: log permite dizer se o limitador é pacing, CPU do
    jogo ou submissão GL, com o período pedido e o efetivo.

- [ ] P0-3. Heap físico e orçamento real
  - [ ] Rodar o build atual no Zeebo físico e capturar `GETRAMFREE`
    (`livre`, `total`, `maior bloco`) depois do EGL, depois do boot do
    jogo e durante uma luta.
  - [ ] Registrar build/hash exato e layout instalado; seguir o modelo do
    checklist físico do SA1 e criar o equivalente do CvS2 em
    `docs/checklist-teste-zeebo-fisico.md` (heap, áudio, controles, GLES,
    evidência; log em arquivo/serial, não só DBGPRINTF transitório).
  - [ ] Anotar mínimo livre e maior bloco ao longo de uma sessão de 10 min.
  - [ ] Gravar o log de boot/cena em `udata/` ou serial conforme o método do
    SA1 (`prof=1L`/`tprof.log` como referência), sem estourar 64 KB.
  - Critério de pronto: existe uma medição física, não a inferência do HLE
    (o HLE mostra ~64 MiB livres e não prova o heap de 32 MiB).

- [ ] P0-4. Enxugar BSS de debug
  - [ ] Remover `smoke_frame` (~969 KB) do build de release; hoje o
    `cvs2_gles_smoke.o` está sempre linkado no mem16.
  - [ ] Manter `first_frame` de `rd.c`: ele é o `RD_FRAME` real do jogo,
    não buffer de diagnóstico; não remover.
  - [ ] Auditar outros arrays estáticos grandes só se forem de probe/build
    de teste.
  - Critério de pronto: `.mod` de release sem `smoke_frame`; margem contra
    32 MiB atualizada (~969 KB a mais de folga).

- [ ] P0-5. Fechar o probe de áudio por PAK
  - [ ] Compilar e rodar `AUDIO_PROBE_PAK` já iniciado no `m0.c`/Makefile.
  - [ ] Testar com um asset real do `CVS2DISC.PAK` (preferir um ADX ou
    conversão dele) e registrar `IFile`/PAK + `MMD_BUFFER` + `IMedia`.
  - Critério de pronto: bytes do PAK chegam ao IMedia e a captura de áudio
    tem energia; retorno 0 isolado não conta.

## P1 — Vertical slice jogável

- [ ] P1-1. Isolar e corrigir o renderer visual
  - [ ] Diagnosticar o caminho de UV/textura antes de mexer novamente no
    clip global: o probe já viu 2.781/2.784 centroides RGB565 não pretos na
    CPU com UV original, enquanto a saída GL ficava preta e `UV=(0.5,0.5)`
    expunha cinza.
  - [ ] Fazer um quad/triângulo `RD_SCENE` de referência com o mesmo
    estado, paleta e textura do jogo; comparar upload, `uv_mode`/flip,
    clamp, filtro e coordenadas com o esperado.
  - [ ] Comparar o caminho de projeção atual (guard band, clip em
    screen-space, mapa de depth e escala de `w`) com o contrato de
    `rd_gl1.c`/`rd_soft.c` em uma cena fixa, não em capturas diferentes.
  - [ ] Separar `RD_FRONT`/HUD/sprites do `RD_SCENE` para não misturar
    falha 3D com falha 2D.
  - Critério de pronto: palco + personagens + HUD reconhecíveis no mesmo
    frame de referência; uma mudança de renderer pode ser avaliada por A/B.

- [ ] P1-2. Orçamento e estado de GLES/CPU
  - [ ] Adicionar cache de estado GL no backend (textura ligada, parâmetros
    de filtro/wrap, blend, depth test/mask, pointers e matrizes): evitar
    chamadas repetidas por triângulo.
  - [ ] Agrupar triângulos consecutivos com mesmo estado/textura quando
    possível; medir `DrawArrays`/`BindTexture` no histograma do zeebx.
  - [ ] Subir texturas 16-bit (565/5551/4444) direto quando a fonte for
    16 bits; considerar `OES_compressed_paletted_texture` depois.
  - [ ] Limitar o cache de texturas por bytes (hoje: 32 entradas fixas,
    RGBA8888) e remover a conversão RGBA8888 quando a fonte já for 16 bits.
  - [ ] Implementar alpha bleed para cutout/ARGB4444 se aparecer contorno
    ou cor suja em texels transparentes.
  - [ ] Decidir mipmaps nativos (cadeia completa 0..q até 1×1) só depois
    de a cena base estar correta.
  - Critério de pronto: contagem de chamadas GL por frame cai sem mudar a
    imagem; nenhum pico de alocação RGBA acima do maior bloco livre.

- [ ] P1-3. Áudio real do jogo (atalho SA1: MP3/IMA, sem AICA)
  - [ ] Confirmar o alvo: música de luta é `ADX_ST00.BIN` (stream 537,
    `song_tbl[0]`), não `DPWWW/BGM.MID`.
  - [ ] Converter `ADX_STxx.BIN` para MP3 128k estéreo no host; se o header
    tiver laço, gerar `nome.mp3` + `nome_lp.mp3` e encadear no
    `MM_STATUS_DONE`.
  - [ ] Testar MP3 por arquivo (`MMD_FILE_NAME`) no zeebx; o probe de WAV
    por arquivo ficou mudo, mas o SA1 toca MP3 por arquivo — validar antes
    de descartar esse caminho.
  - [ ] Vozes/efeitos curtos em IMA ADPCM mono 22.050 Hz via `MMD_BUFFER`.
  - [ ] Para `DPETC/DP2SOUND.MLT` (SMLT), renderizar clips no host com o
    backend de som do decomp e tocar por IMA (conceito do `sfx_render` do
    SA1); não portar AICA/ARM7.
  - [ ] Respeitar o limite de 4 objetos codificados (`IMedia`): por
    exemplo 1 música + 1 voz + pool de 2 SFX.
  - [ ] Interceptar `ADXT_*`/`sdMidi*`/chamadas de som do CvS2 com um shim
    mínimo e validar por WAV capturado/correlação, não por log de "play".
  - Critério de pronto: música de luta audível e capturada, pelo menos um
    SFX e uma voz/curto simultâneos sem estourar o pool.

- [ ] P1-4. Entrada, luta e estado
  - [ ] Mapear os seis ataques + direcional no Z-Pad/IHID e confirmar
    holds, bordas e troca de UID como o SA1 fez.
  - [ ] Garantir a luta completa 1P vs CPU sem fault (script repetível).
  - [ ] Adicionar `CVS2_DEBUG_FIGHT=estágio,char1,char2` (ou caminho
    equivalente) para entrar direto numa luta fixa; reduzir a dependência
    de 195 s de navegação de menus.
  - [ ] Só depois considerar saves/VMU; para o MVP, opções de teste/
    unlock-all são suficientes, sem criar sistema novo.
  - Critério de pronto: script de input vence uma luta ou termina um
    round/tempo de forma reproduzível, com HUD funcional.

- [ ] P1-5. Gates de build e regressão
  - [ ] Criar `check.sh` compacto do CvS2: `AEEMod_Load` em 0, zero
    VFP/coproc 10/11, 11 testes de `gen_host_brew.py`, smoke GLES/IHID e
    um frame determinístico.
  - [ ] Adicionar carimbo de flags/versão do build e hash do `.mod`/dados
    usados no teste (modelo `keep_build`/manifest do SA1 adaptado).
  - [ ] Criar um hash de estado do que chega ao GL (ou hash dos
    `RD_FRAME` submetidos) para detectar regressões de desenho sem
    confundir com mudança de timing.
  - Critério de pronto: um comando falha se o port quebrar; referência de
    frame é regenerada só quando a mudança visual é intencional.

## P2 — Consolidação e performance

- [ ] P2-1. Perfil de CPU ARM11 sem VFP
  - [ ] Usar `zeebx --profile`/amostragem de PC e contagem de instruções
    para separar jogo (soft-float, NL/matemática, colisão) de render.
  - [ ] Não declarar gargalo de GPU/fill antes de medir; o SA1 viu ~88% do
    quadro em código do jogo e ~63,7% em soft-float.
  - [ ] Se o jogo for o gargalo, investigar ponto fixo/inteiro em math/NL,
    `-O2` em arquivos quentes e eliminação de chamadas soft-float em
    massa; validar equivalência numérica no host antes de trocar.

- [ ] P2-2. Gerenciamento de textura/memória
  - [ ] Cache de textura com limite em bytes e política de evicção (hoje:
    32 entradas fixas, RGBA8888).
  - [ ] Instrumentar `ttex`-like: texturas vivas, KB RGBA vs 16 bpp,
    uploads por formato.
  - [ ] Avaliar paletted nativo/ATITC só depois de medir ganho e suporte
    real no aparelho.

- [ ] P2-3. Overlays se e somente se o heap não couber
  - [ ] Só se a medição física mostrar que `.mod` + áudio/texturas passa
    de 32 MiB: adotar o padrão SA1 de código/dados por área carregados
    sob demanda com flush via `IMemCache1`.
  - [ ] Preservar `.mod` + overlays/dados do mesmo build em diretórios de
    `keep`, nunca misturar versões.

## P3 — Polimento e extras (fora do MVP inicial)

- [ ] P3-1. Mipmaps nativos completos e filtros finos.
- [ ] P3-2. Fog, offset color, deep-triangle splitting e two-pass alpha.
- [ ] P3-3. Paletted/ATITC e otimizações de upload.
- [ ] P3-4. Dynamic resolution via `eglSetSurfaceScaleQUALCOMM` (só se
  fill for gargalo medido; no SA1 não era).
- [ ] P3-5. Save/VMU persistente, netplay, modos extras e polimento de
  apresentação.

## Atalhos aceitáveis (decisões de escopo)

- [ ] Aceitar conversão offline de assets no host (ADX→MP3/IMA, SFX de
  MLT→IMA) em vez de portar AICA.
- [ ] Aceitar mono/22 kHz para curtos e 128k para música no primeiro
  vertical slice.
- [ ] Adiar mipmaps, fog, paletted nativo, blending perfeito e ordenação
  fina até a cena base/HUD estarem corretos.
- [ ] Cortar netplay, VMU/save persistente, intro/créditos, modos extras,
  vozes e efeitos não usados na luta.
- [ ] Usar clock fixo, input por frame, screenshots e WAV do port Linux
  0.9.7 como oráculo de regressão.
- [ ] Carregar uma música por luta e poucos SFX; não mapear todo o sistema
  de som antes do MVP.

## Anti-atalhos (evitar)

- [ ] Não mexer no renderer sem cena determinística/A-B; seleção variável
  entre runs invalida a comparação.
- [ ] Não usar `MMD_FILE_NAME` como caminho principal sem testar MP3; o
  caminho com evidência no HLE até aqui é `MMD_BUFFER`.
- [ ] Não tratar `DPWWW/BGM.MID` como música de luta.
- [ ] Não confiar no heap de 64 MiB do HLE como se fosse o console.
- [ ] Não gastar tempo em mipmaps/fog/paletted antes de o palco/HUD
  aparecerem corretamente.
- [ ] Não portar AICA/driver de som completo antes de uma luta estável.
- [ ] Não copiar código do SA1 (licença upstream não declarada); copiar
  somente padrões e lições.
- [ ] Não usar `GETUPTIMEMS()` para pacing no `.mod` (retorna 0).
- [ ] Não perder `.mod`/dados/overlays do mesmo build: A/B com artefatos
  misturados não vale.
