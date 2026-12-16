# Estudo 03 — mapa inicial de `~/projects/zeeb*`

Status: levantamento documental inicial, não auditoria integral de cada checkout. A leitura paralela cobriu README/INDEX/ROADMAP e caminhos de plataforma indicados; detalhes e lacunas abaixo estão separados. Nenhum outro repositório foi alterado, compilado ou executado nesta etapa. Os diretórios `zeebo-61u.key-crack` e `zeebo-exploit-z2shell` foram excluídos; em LLE/OS não foram abertos firmware, NAND, keys, dumps nem projetos Ghidra.

## Mapa dos diretórios encontrados

| Diretório | Papel observado | Relevância para o MVP CvS2 |
|---|---|---|
| `zeebo/` | Página/KB de arquitetura do console. | Fonte de fatos; não é código de plataforma para integrar. |
| `zeebo-61u.key-crack/` | Projeto de chave/firmware. | Excluído do estudo por restrição explícita. |
| `zeebo-betterzwheel/` | Shell alternativo da Z-Wheel. `shell/src/bzw.c` demonstra `IFileMgr`/`IFile` para arquivos do shell. | Padrão de ABI BREW e IFile para comparar; não copiar código do shell. |
| `zeebo-dynarmic-bringup/` | Protótipo JIT para o caminho LLE. | Fora da rota do applet CvS2/BREW. |
| `zeebo-emulator/` | Pesquisa/KB; `curupira/` tem diretórios de build e ferramentas, enquanto `research/sources/zeebulator/src2/core/brew/despacho.*` pertence ao clone de Zeebulator. | Usar a KB como referência; não atribuir o código clonado a um HLE local nem copiá-lo. |
| `zeebo-exploit-z2shell/` | Projeto de exploit. | Excluído do estudo por restrição explícita. |
| `zeebo-lab/` | Bancada black-box com Infuse como oráculo comportamental; README proíbe decompilar Infuse. | Pode validar comportamento observável, não a implementação nem o hardware do port. |
| `zeebo-lle/` | Emulador LLE/firmware, com documentação separada de GPU/áudio/QDSP5. | Não é necessário para o MVP BREW. Escopo limitado a docs/source de arquitetura; firmware não analisado. |
| `zeebo-lle-audit-f7dea3a/` | Snapshot de auditoria LLE. | Referência documental limitada; não é dependência do port. |
| `zeebo-more-controllers/` | Probe BREW de IHID e núcleo portátil de inventário de controles. README declara que o boot no zeebx é evidência HLE, não teste físico. | Referência para UID/eventos; controle físico ainda precisa de validação no console. |
| `zeebo-pendrive/` | Diretório de ROMs, listas e artefatos de distribuição. | Não é fonte de implementação; conteúdo comercial/firmware foi deixado intocado. |
| `zeebo-wiki/` | Base curada sobre hardware/API. | Índice de fontes; confirmar fatos em documentação primária e marcar páginas antigas. |
| `zeebo_demoscene/` | Demo BREW com SDK oficial, pipeline `.mod`/`.mif`, EGL/GLES e probe gráfico. Makefile/README documentam `elf2mod` e o SDK externo. | Referência do empacotamento e do bring-up M0, não do render do jogo. |
| `zeebo_weird_os/` | Pesquisa do sistema/board e build de Linux/OKL4. | Contexto de hardware; fora do caminho normal de um `.mod` BREW. Só docs consultadas. |
| `zeebulator-upstream/` | Emulador HLE ARMv6 em C++. README declara estágio inicial; status pode estar defasado em relação a notas recentes. | Oráculo/estudo de ABI somente; não copiar código. |
| `zeebx-emu/` | Emulador HLE Rust. O checkout local estava na branch `speedhack`; comparação git confirmou `dev...upstream/development = 0/761` e `dev...upstream/master = 0/773`. | Harness HLE importante, mas comportamento depende da versão/build; não tocar no checkout sem autorização. |
| `zeebx-emu-copytex/` | Checkout de trabalho/fork com suporte de paridade GLES do console. | Executar testes HLE já configurados; não tomar como prova de hardware nem copiar código. |

## O que já pode orientar o port

- O CvS2 deve continuar no applet BREW com a SDK oficial, não no caminho LLE. `zeebo_demoscene` confirma o molde geral de `.mod` + `.mif` e `elf2mod`; o CvS2 já tem build próprio e gates mais completos.
- Para o console, usar as entradas GLES `x` de ponto fixo e validar contra GLES 1.0-CM. A documentação da demo ainda traz texto sobre GLES 1.1/IGL que não deve prevalecer sobre o dump de console e `docs/vendor/zeebo-gl-real-console.md` do CvS2.
- `zeebo-more-controllers` e `zeebo-betterzwheel` ajudam a comparar IHID/IFile, mas seus resultados são de HLE ou do shell; não demonstram HID físico, heap do jogo nem o desempenho do render CvS2.
- `zeebx-emu` e `zeebx-emu-copytex` são versões diferentes. Antes de inferir comportamento de uma captura, registrar qual binário e build foram usados. Um run HLE bem-sucedido não comprova heap, driver GLES ou controles físicos.
- `zeebo-lle`, `zeebo-lle-audit-f7dea3a` e `zeebo_weird_os` não devem desviar o MVP para firmware/boot de baixo nível. Permanecem fora da cadeia de build CvS2.

## Cross-check do input no M1 CvS2

O adaptador do CvS2 usa IHID diretamente em `ports/port/zeebo/m0.c`:
consulta `AEEUID_HID_Joystick_Device`, abre o primeiro handle, drena até oito
`IHIDDevice_GetNextButtonEvent` por tick e trata `AEE_ENOMORE` e `EFAILED` como
fila vazia. Mapeia D-pad, Start, quatro botões de face e quatro ombros em bits
PDS; `cvs2_zeebo_maple.c` calcula `on/off/press/release`. Não encontrei leitura
de eixos analógicos nesse caminho — não é requisito essencial para um fighter,
mas o pad físico continua sem validação.

Isso coincide com a descoberta do ZHP de que a consulta deve usar o UID de
joystick, não tipo 0. O último run CvS2 HLE entregou 40 toques e chegou a um
quadro de luta com HUD/FIGHT; prova o caminho digital no emulador, não HID real.
O ZHP é um probe independente; não copiar seu código.

## Cross-check do áudio no ecossistema

`zeebo-lab/notes/2026-08-31_dd-boot-audio-oracle.md` registra a música de Double Dragon audível via Infuse A1; `2026-08-31_zeebulator-ddaudio-milestone.md` descreve uma síntese SoundFont no Zeebulator com redirecionamento experimental. São evidências de oracle/HLE, não de áudio nativo BREW. O Developer Guide 0.97 §9 lista MIDI/IMA ADPCM/PCM/MP3 e limita simultaneidade a quatro objetos de cada grupo; MP3 fica restrito ao decoder 1.

No CvS2, `cvs2_adxf_ifile.c` só fornece I/O para ADXF e o build mem16 ainda usa stubs fracos de `ADXT_*`. Os probes M0 com `MMD_FILE_NAME` retornaram sucesso, mas o HLE gerou silêncio. Já os probes `MMD_BUFFER`, alimentados por `IFileMgr`, tocaram WAV PCM (pico 0,125), WAV IMA ADPCM (0,128) e `BGM.MID` (0,608) no `zeebx-emu-copytex/target/release/zeebx`; o tom e o IMA tocaram por 2 s, depois silêncio. Capturas/logs confirmam playback HLE. Os testes usam arquivos soltos, não o PAK do jogo; não validam console nem timbre CMX físico. Próximo gate: entregar um asset CvS2 via `cvs2_ifile_brew`/PAK como `MMD_BUFFER`, depois mapear MLT/AFS e eventos reais.

## Divergências e limites de evidência

- `zeebo_demoscene/README.md` diz “Fase 0 e célula 0”; `doc/CAPACIDADES.md` ainda descreve o teste grande de `glColorPointer` como falho, enquanto `doc/diario.md` registra a causa e a aprovação da célula 12/grade. Tratar README/CAPACIDADES como desatualizados nesse ponto; não usar o resultado antigo como limite do driver.
- `zeebo-emulator/README.md` e `INDEX.md` dizem “research & planning/sem código próprio”; o arquivo `despacho.cpp` encontrado está em `research/sources/zeebulator/`, e o `curupira/` local listado aqui contém build dirs/ferramentas, não esse fonte. Não atribuir o clone ao projeto local; revisão de branches e histórico ainda falta.
- `zeebulator-upstream/README.md` também declara “early development”; notas ou testes mais novos podem contradizê-lo. O estudo profundo desses arquivos ainda falta.
- Em `zeebx-emu`, a branch local `dev` está 761 commits atrás de `upstream/development`; o código lido anteriormente em `speedhack` e o binário usado nos runs não são automaticamente a mesma fonte.
- O estudo desta passada não revisou integralmente todos os ROADMAPs, testes, licenças, working trees e fontes dos 17 diretórios. Não se considera concluído o pedido “estude todo `~/projects/zeeb*`”.

## Próximos passos do estudo e do MVP

1. Continuar a auditoria documental por subsistema: status/licenças/branch de cada repo, SDK oficial, IHID, IFile, GLES 1.0 e áudio; sem executar conteúdo externo.
2. Para CvS2, terminar uma captura determinística da mesma luta/estágio antes de atribuir diferença visual à profundidade ou clipping. O build atual segue experimental e o palco ainda não é reconhecível.
3. Manter as fronteiras claras: referência de ABI/HLE ≠ código para copiar; aprovação no emulador ≠ aprovação física; material de firmware/exploit permanece excluído.
