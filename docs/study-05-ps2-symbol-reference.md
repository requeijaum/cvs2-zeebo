# Referência PS2 americana de CvS2 (`SLUS-20246`): auditoria de símbolos e assets

## 1. Proveniência e formato da imagem

A imagem auditada fica fora do repositório, em `$CVS2_DATA/cvs2-ps2-symbol-audit/` (extraída de `$CVS2_DATA/Capcom vs. SNK 2 - Mark of the Millennium 2001 (USA).zip`, 173.525.067 B, comentário `TORRENTZIPPED-9DA45616`):

- Arquivo extraído: `Capcom vs. SNK 2 - Mark of the Millennium 2001 (USA).iso`
  - Tamanho: `224.133.120 B` (`109.440` setores lógicos de `2.048 B`). `7z` reconhece ISO9660 e o PVD tem assinatura `CD001`: é uma imagem *cooked* com setores de dados de 2.048 B, não uma imagem bruta BIN/CUE de 2.352 B/setor. Isso não prova procedência nem fidelidade contra um dump de referência; nenhuma comparação externa foi feita.
  - CRC32: `79595100`
  - MD5: `d74698b5a361b1ef59029a0d9f8f2337`
  - SHA-1: `13d4df923e9e741f481d72199ca1713efe8a3f60`
- `SYSTEM.CNF` (`56 B`): `BOOT2 = cdrom0:\SLUS_202.46;1`, `VER = 1.01`, `VMODE = NTSC` — edição americana de varejo (`SLUS-20246`).

## 2. Anatomia verificada do executável `SLUS_202.46`

- Tamanho: `4.854.308 B`
- Hashes:
  - CRC32: `a9f7a6dc`
  - MD5: `c3d7795d6609aa66d6c39deb45e6cfdd`
  - SHA-1: `037d8b486b5cdeccae12299ced6a89292cffc0c3`
  - SHA-256: `46ab088ecadb7b4542c397bdd63747931260dbc040f08fa2fca8593e3e1dad2d`
- Cabeçalho ELF (`readelf -h -SW`):
  - `ELF32` little-endian, `Type: EXEC`, entry `0x00100008`; `Machine: MIPS R3000` é o nome genérico que o `readelf` usa para `EM_MIPS`.
  - `e_flags=0x20924000` é decodificado como `5900, eabi64, mips3`; isso é consistente com o alvo PS2 Emotion Engine/R5900. O arquivo, porém, continua sendo ELF32; não deve ser descrito como ELF64.
  - `.comment` (`43 B`) contém `MW MIPS C Compiler (2.4.1.01)` e `PlayStation2`. A tabela também contém 376 marcadores `__gnu_compiled_c`/`gcc2_compiled.`; isso não identifica quais objetos foram compilados por cada toolchain.

### Versões do compilador: o que sabemos

| Plataforma | Código do jogo reconstruído byte a byte | Bibliotecas / ressalvas |
|---|---|---|
| NAOMI | Hitachi SHC 5.1 Release 08 (`pcv51r08`), assembler `asmsh` 4.0, linker `lnk` 6.0A e `elf2bin`, conforme o README upstream. | A biblioteca de som foi compilada com SHC 5.1 Release 01; não confundir isso com o compilador do código do jogo. |
| Dreamcast | O build `dc` usa o mesmo SHC 5.1 Release 08 para o programa do jogo. | A biblioteca de som usa SHC 5.1 Release 01; a biblioteca de modem C++ usa `shcpp` do SHC 5.0 Release 28 (`pcv5r28`). Bibliotecas Katana/ADX adicionais são precompiladas. |
| PS2 | O ELF confirma apenas o marcador `MW MIPS C Compiler (2.4.1.01)`. | Esse `.comment` não distingue releases: o mesmo texto aparece em CodeWarrior PS2 2.4, 3.0, 3.01 e 3.04. A versão exata usada pela Capcom continua sem prova. |

O executável PS2 no ISO tem data de arquivo `2001-09-20`; o candidato público CodeWarrior PS2 3.0 que localizei foi construído em `2001-11-26`. Isso torna a família 2.4 uma hipótese cronologicamente mais provável, mas não exclui uma versão interna/pré-release de 3.0 e não é identificação conclusiva. O catálogo de releases Metrowerks e a página de referência MWCC registram que `.comment = "MW MIPS C Compiler (2.4.1.01)"` é compartilhado por várias releases; o item Archive.org `metrowerks-ps2-compiler` descreve IDEs 3.01 e 3.04, então ele não resolve sozinho qual compilador produziu CvS2. A evidência de SHC vem das instruções de build byte-a-byte em `docs/README-upstream.md` e dos hashes do item `NaomiSDK`.

Fontes consultadas: https://archive.org/details/NaomiSDK ; https://github.com/decompme/compilers/releases/tag/compilers ; https://daniel-mccarthy.github.io/MW/ ; https://decomp.wiki/compilers/MWCC ; https://archive.org/details/metrowerks-ps2-compiler .

Baixei, sem executar, os três pacotes SHC indicados pelo README e um candidato PS2 para inspeção local:

| Arquivo | Fonte | SHA verificado | Interpretação |
|---|---|---|---|
| `pcv51r08.zip` | Internet Archive, item `NaomiSDK` | SHA-1 `104e78c75f83a70b023850daa1ea3b729e852ab2` | Compiler principal SHC 5.1 Release 08. |
| `pcv51r01.zip` | Internet Archive, item `NaomiSDK` | SHA-1 `d219742f1388d67db84252bebc25739d4384f191` | Release 01, necessário para a biblioteca de som. |
| `pcv5r28.zip` | Internet Archive, item `NaomiSDK` | SHA-1 `fb6c49b2c8dba63e26ea59f41bdda080f4872217` | Release 28, necessário para a biblioteca de modem Dreamcast. |
| `mwcps2-2.4-001213.tar.gz` | GitHub `decompme/compilers` | SHA-256 `0ebe09436b4163c3a109b0431517281501d2de1bd5a0b049d33057710a943e3e` | Candidato CodeWarrior PS2 2.4.0, Engineering Build 0017; os recursos de `mwccps2.exe` e `mwldps2.exe` confirmam esse texto. Não prova que foi a versão do CvS2. |

Os três ZIPs SHC passaram `7z t`; o tarball PS2 foi listado com sucesso. Os arquivos estão em `$CVS2_DATA/cvs2-toolchain-audit/downloads/`, fora do repositório, e não foram instalados nem executados. O acesso público aos arquivos não estabelece licença de uso.

Para identificar o build PS2 com certeza, o próximo teste é comparar bytes de funções compartilhadas entre `SLUS_202.46` e o código C contra builds de candidatos 2.4/3.0 com flags compatíveis; a string `.comment`, sozinha, não serve como discriminador.

- Seções relevantes presentes:
  - `main` (`PROGBITS`, VMA `0x00100000`, tamanho `0x2F1F00` = `3.088.128 B`, flags WAX): seção carregável combinada de código/dados.
  - `.strtab` (`0x053EFD` = `343.805 B`) e `.symtab` (`0x06A110` = `434.448 B`, `27.153` entradas, `20.359 LOCAL` + `6.794 GLOBAL`).
  - `.relmain` (`REL`, `0x0D6710` = `878.352 B`, `109.794` entradas): tabela de relocações ELF para `main`; pode ajudar a seguir referências, mas não basta sozinha para atribuir semântica a uma tabela.
  - `.mwcats` (`0x01A958` = `108.888 B`): seção proprietária; seu conteúdo/formato não foi decodificado.
  - Não há seções `.debug_*`/`.mdebug` nem símbolos ELF `FILE`. Os `OBJECT` nomeados não fornecem, por si, layouts de `struct` ou offsets de campos.

### Decomposição das 27.153 entradas de `.symtab`

A contagem bruta de `27.152` entradas não vazias não pode ser lida como total de símbolos de código/dados:

| Tipo ELF | Entradas | Nomes únicos | Observação |
|---|---:|---:|---|
| `FUNC` | 13.902 | 13.268 | Símbolos de função nomeados; inclui código de jogo, bibliotecas e plataforma. Nenhum nome começa com `FUN_`. |
| `OBJECT` | 10.172 | 7.626 | Símbolos de objetos nomeados, incluindo repetidos em unidades compiladas diferentes. |
| `NOTYPE` | 2.526 | 1.323 | 1 entrada sem nome, 376 marcadores `__gnu_compiled_c`/`gcc2_compiled.` e 2.149 outras entradas nomeadas. |
| `SECTION` | 553 | 8 | Símbolos de seção repetidos entre unidades objeto. |

## 3. Cruzamento real com a decomp (`functions*.tsv`, `symbols_dc.txt` e stubs Zeebo)

O `docs/README-upstream.md` diz que a versão PS2 americana preservou nomes de cerca de 9.700 rotinas e arquivos de lutadores. Isso é uma estimativa do README, não a contagem bruta de funções do ELF. As métricas abaixo foram recalculadas nesta auditoria. Extraí nomes `FUNC` com `readelf -sW` e comparei igualdade literal com a coluna `name` dos TSVs; são interseções nominais, não prova de equivalência de implementação.

- `functions.tsv` (arcade JP): 11.298 entradas; 9.368 entradas (82,9%) têm nome igual no ELF PS2. São 10.695 nomes únicos no TSV, dos quais 8.769 coincidem. No subconjunto `src/` fora de bibliotecas: 9.822 entradas, 9.223 nomes únicos, 9.358 entradas e 8.759 nomes únicos coincidentes.
- `functions_us.tsv` (arcade US): 11.319 entradas; 9.386 (82,9%) coincidem por nome; 10.716 nomes únicos no TSV, 8.787 coincidentes.
- `functions_dc.tsv` (Dreamcast JP): 15.557 entradas, 14.925 nomes únicos; 11.820 entradas (76,0%) e 11.189 nomes únicos (75,0%) coincidem com o ELF PS2. No subconjunto `src/` fora de bibliotecas: 11.929 entradas, 11.298 nomes únicos; 11.322 entradas e 10.691 nomes únicos coincidem (94,9% das entradas / 94,6% dos nomes). Restam 607 nomes de `src/` sem correspondência exata no ELF PS2, distribuídos em 92 arquivos; os maiores grupos são `src/vms.c` (52), `src/dc/sycom.c` (37), `src/sound.c` (33), `src/tex_load.c` (32) e `src/pl_com.c` (32). Nome ausente não prova função exclusiva ou equivalente com outro nome.

Há 2.079 nomes únicos `FUNC` no ELF PS2 que não aparecem em `functions_dc.tsv`. Exemplos verificados incluem `scePadPortClose`, `usbkbdm_init`, `ADXPS2_WaitVsync` e `AR_camera_init`; não classifiquei os 2.079 em bloco, pois o conjunto mistura código do jogo, bibliotecas e plataforma.

- Nos 191 weak stubs contados em `ports/port/zeebo/cvs2_game_stubs.c`, 26 nomes também são `FUNC` no ELF: 16 `ADXF_*`/`ADXT_*` e 10 funções padrão C (`abs`, `abort`, `sprintf`, `sqrtf`, `strcat`, `strchr`, `strcspn`, `strncpy`, `strstr`, `vsprintf`).
- O upstream tem uma implementação C de reprodução ADX Dreamcast em `ports/port/dc/dc_adx.c`, que mistura saída pelo caminho `Snd`/AICA. `ports/port/zeebo/cvs2_adxf_ifile.c` adapta leitura ADXF ao shim GDFS sobre IFile, mas o build Zeebo ainda usa os weak stubs e não liga esse player nem o conecta a uma saída BREW/IMedia. Portanto `dc_adx.c` é referência de semântica/decodificação, não uma integração pronta nem prova de áudio no Zeebo.
- O ELF PS2 contém a string `cdrom0:\MODULES\CRI_ADXI.IRX;1` e símbolos `sceSifLoadModule`; a ISO contém esse IRX (226.446 B). Isso sugere uma rota de módulo IOP, mas a chamada não foi rastreada até o ponto de uso e não foi executada; não afirmo que o streaming esteja delegado a ele.

## 4. Inspeção dos containers de dados do disco PS2 (`PS2/*.AFS`)

`PS2/0FLIST.DIR` (`44 B`) lista em ASCII os quatro containers `afs00.afs`..`afs03.afs`. Os índices AFS foram lidos diretamente do ISO; os rótulos abaixo descrevem somente cabeçalhos e prefixos observados, não uma identificação completa dos assets.

| Container | Tamanho | Entradas | Evidência verificada | Limite para o port Zeebo (base Dreamcast) |
|---|---:|---:|---|---|
| `PS2/AFS00.AFS` | 93.315.072 B | 38 | As 38 entradas começam com a assinatura ADX `0x8000`, têm 2 canais e 48.000 Hz. Há dois offsets de início dos dados no cabeçalho (`0x07FC` em 31 entradas, `0x0020` em 7). O workspace Dreamcast tem 38 ADX estéreo a 44.100 Hz. Só a contagem/formato básico bate; não comparei faixas par a par. | Não é substituto direto do áudio Dreamcast; a taxa difere e não foi verificada a identidade/conversão das faixas. |
| `PS2/AFS01.AFS` | 26.599.424 B | 67 | Todas começam pelos bytes `40 00 00 00`; o formato e o conteúdo não foram decodificados. | Não inferir que são pacotes de personagens nem tentar usar no port sem identificar o formato. |
| `PS2/AFS02.AFS` | 95.610.880 B | 518 | Prefixos mistos: 2 entradas começam com assinatura `TIM2`, 1 com `ASK `, 51 com zeros; as demais têm outros prefixos. O ELF contém 518 strings distintas `ps2/work/...`; igualdade de contagens não prova associação índice-a-arquivo. | Inventário parcial; não afirmar que todas são texturas/modelos ou que correspondem em ordem às strings. Não é PAK Dreamcast. |
| `PS2/AFS03.AFS` | 931.840 B | 17 | Prefixos observados: 4 `PS2D`, 11 `00 00 01 00`, 1 `BOOT`, 1 `PS2X`; formatos não decodificados. | Conteúdo não identificado e sem uso direto demonstrado no port. |

## 5. Conclusão corrigida: valor marginal para o port

- Para nomes de funções de jogo, o ganho do ELF é limitado: 10.691 dos 11.298 nomes de `src/` Dreamcast fora de bibliotecas (94,6%) têm correspondência textual no ELF PS2. Isso confirma que o mapa já está amplamente nomeado, mas não prova que cada função de mesmo nome tenha corpo idêntico. O README upstream atribui cerca de 9.700 nomes à versão PS2; não equiparar essa estimativa ao total bruto de `FUNC` do ELF.
- Dos 7.626 nomes únicos `OBJECT` no PS2, 605 também aparecem em `symbols_dc.txt`; os 7.021 restantes são apenas nomes sem interseção textual, não 7.021 globals Dreamcast faltantes. Muitos podem ser estáticos de unidades PS2, bibliotecas e plataforma. Só vale investigar um deles quando houver uma variável/tabela concreta que bloqueie o port; `.relmain` pode ajudar a seguir referências, mas não fornece tipos/layouts.
- Não transportar endereços/código MIPS, nem substituir o PAK Dreamcast pelos AFS PS2. O inventário AFS acima é parcial e não demonstra equivalência entre assets; a comparação de áudio foi só por cabeçalho, não por conteúdo.
- O ELF não resolve a integração de áudio: a implementação DC em `dc_adx.c` não está ligada no build Zeebo e depende do caminho de saída `Snd`/AICA. O adapter ADXF sobre IFile resolve a parte de leitura; o decoder/output BREW ainda precisa ser integrado e capturado. A menção a `CRI_ADXI.IRX` no ELF não comprova sua função em runtime.
- Mantive a ISO e o executável somente em `$CVS2_DATA/cvs2-ps2-symbol-audit/`; nenhum binário ou asset de jogo foi adicionado ao Git. Atualizei `README.md` e `docs/data-and-refrun.md` com os metadados da auditoria.

## 6. Limites ainda em aberto

Não comparei a ISO *cooked* com um hash/dat externo; não decodifiquei o conteúdo completo de AFS01/02/03 nem associei os 518 caminhos `ps2/work/` às entradas AFS; não fiz diff de corpos PS2↔Dreamcast nem uma tabela semântica dos `OBJECT`. Esses trabalhos só se justificam por uma lacuna concreta do roadmap; não são pré-requisitos para retomar o renderer e a integração BREW do port.
