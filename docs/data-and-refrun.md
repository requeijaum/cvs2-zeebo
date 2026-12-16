# Dados de jogo e execução de referência (Linux 0.9.7)

Workspace pesado (SSD): `~/cvs2_data/`
(cartão `~/ROMS` é exFAT montado read-only).

## Discos (CHD)

| Arquivo | Tam. | CHD SHA1 | Notas |
|---|---|---|---|
| `cvs2_dc_ateam.chd` (cópia do cartão, `dreamcast/... (Derek Pascarella).chd`) | 188.072.633 B | `7cb14fe4a4e705056a10a1610422728828b92bb7` | Dreamcast JP + patch EN ATEAM v1.0; 3 trilhas: T1 Mode1/300, T2 Audio/44700, T3 Mode1/504150; logical 1.344.324.096 B |
| `Capcom vs. SNK 2 - Millionaire Fighting 2001 (JP) (2001) (Versus Fighting) (CHD) (Dreamcast).chd` | 186.605.186 B | `52b37edf055882b4ea05f96be751b389006a961b` | Dreamcast JP "original" (zip baixado); T1 Mode1/450, T2 Audio/44550, T3 Mode1/504150; logical 1.344.333.888 B |

Cartão também tem `arcade/cvs2.zip` e `arcade/cvs2mf.zip` (8.333.788 B, 33 arquivos,
PIC `317-5078-com.pic`), mas **não tem CHD arcade** (gdl-0007a/0008).

No workspace de dados há ainda `Capcom vs. SNK 2 - Mark of the Millennium 2001 (USA).zip`
(`173.525.067 B`, ISO9660 *cooked* de `224.133.120 B`, SHA-1 `13d4df923e9e741f481d72199ca1713efe8a3f60`),
contendo `SLUS_202.46` (`4.854.308 B`, ELF32 MIPS R5900 não stripped) e
`PS2/AFS00..03.AFS`; a auditoria de símbolos, stubs e inventário parcial dos AFS está em
`docs/study-05-ps2-symbol-reference.md`.

## Referência: port oficial Linux 0.9.7 (AppImage i686)

- Baixado em `tools/cvs2-linux/cvs2-linux-0.9.7.tar.gz` (sha256 OK) e extraído
  com `--appimage-extract` em `tools/cvs2-linux/cvs2-linux-0.9.7/squashfs-root/`
  (`cvs2` 12 MB + `libSDL3.so.0` + `libxkbcommon.so.0`, 16 MB).
- Runtime em `refrun/` (copia de `cvs2` + libs; `refrun/disc/cvs2_dc_ateam.chd`).
  Na primeira execução o port desempacota os arquivos do CHD em `refrun/disc/`.
  A pasta tem 635 entradas no nível raiz (630 arquivos + 5 dirs); recursivamente
  são 707 arquivos incluindo o CHD, 706 arquivos de dados e 226.902.473 B sem
  contar o CHD. Contagens detalhadas em `docs/assets-analysis.md`.
- `chdman extractcd -i cvs2_dc_ateam.chd -o cvs2_dc_ateam.cue -sb` foi rodado
  em `cvs2-gdi-extract/`: gerou CUE e 3 BINs, não GDI. Track 3 tem
  1.185.760.800 B e `file` reconhece o disco ATEAM T1249M V1.001. Um GDI ainda
  não foi gerado porque LBA/padding precisam ser reconciliados com o CHD.
- Rodar headless (renderer soft):
  `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy CVS2_FRAMES=90 CVS2_SHOT=30,89 ./cvs2 --dc`
  Log: `renderer: soft (as asked)`, `dc mode, from .../disc`, `exit ... 60.43 a second`
  (jogo 0.29 ms, draw 1.43 ms por frame no soft).
- `CVS2_PRESS=100:start` avança do aviso de memory card para as telas seguintes;
  cada evento `n:key` mantém P1 por 5 frames a partir de `n` (contador `presented`,
  iniciado em zero). O build Zeebo de teste aceita o mesmo formato e aplica as
  teclas ao contador de waits lógicos do M1; veja `ports/port/zeebo/README.md`.
  `shot_399.bmp` mostra a tela de créditos da equipe de tradução (ATEAM:
  Derek Pascarella, Duralumin, Jesuszilla, hasnopants, Tortita, Justin Gibbins,
  rob2d, Silentscope) — ou seja, o CHD do cartão é mesmo o patch EN.
- `refrun/cvs2.cfg` gerado com as 27 chaves comentadas (doc de settings).

## Captura de referência Linux/HLE (frame de créditos)

A referência foi produzida com o ATEAM Dreamcast, renderer software e input/clock
fixos. O diretório `$CVS2_DATA/cvs2-linux-ref-fixedclock-100start-253f/` contém
`shot_253.bmp`, `frame.log` e o serial log. `CVS2_FRAMELOG` recebe um caminho de
arquivo (não um booleano); passar `1` cria um arquivo literalmente chamado `1`.

```sh
: "${CVS2_DATA:?export CVS2_DATA to your CVS2 data workspace}"
OUT="$CVS2_DATA/cvs2-linux-ref-fixedclock-100start-253f"
cd "$OUT"
LD_LIBRARY_PATH="$OUT${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
CVS2_CLOCK=946684800 CVS2_FPS=36 CVS2_FRAMES=253 \
CVS2_PRESS=100:start CVS2_SHOT=100,253 CVS2_FRAMELOG="$OUT/frame.log" \
./cvs2 --dc
```

O frame 253 do Linux tem hash FNV `2482E08D` em `frame.log`. `CVS2_FPS=36` é só
cadência sintética da captura, próxima do timer de 28 ms do M1; não representa
FPS físico nem prova equivalência do relógio. Comparado ao
`fixed_clock_press100_run_a.bmp` do HLE (`CVS2_CLOCK=946684800`,
`CVS2_PRESS=100:start`), ambos são 640×480 e têm 253 apresentações registradas.
Após normalização RGB, 295.012 de 307.200 pixels são idênticos, erro absoluto
médio por canal 0,0288/255 e máximo 1. A imagem é a tela de créditos da tradução
ATEAM, não combate; o mesmo número de apresentações não prova igualdade de
`RD_FRAME`/estado lógico. O Linux `frame.log` não registra contadores `RD_FRAME`;
referência de luta e contadores ainda pendentes.

## Ferramentas

- `chdman` 0.276, `unzip`, `7z` disponíveis na ideapad; `wine` também.
- `ryzen.local` acessível por SSH (x86_64, 8 núcleos, 13 GB) para builds pesados.
- ideapad sem multilib i386 (`gcc -m32` falha em link); build a partir das fontes
  exigirá `gcc-multilib`+SDL 32 bits (ou usar o binário oficial 0.9.7 como referência).
