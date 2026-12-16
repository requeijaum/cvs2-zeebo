# Dados de jogo e execução de referência (Linux 0.9.7)

Workspace pesado (SSD): `/media/rafaelfrequiao/SSD500/cvs2_data/`
(cartão `/media/rafaelfrequiao/ROMS` é exFAT montado read-only).

## Discos (CHD)

| Arquivo | Tam. | CHD SHA1 | Notas |
|---|---|---|---|
| `cvs2_dc_ateam.chd` (cópia do cartão, `dreamcast/... (Derek Pascarella).chd`) | 188.072.633 B | `7cb14fe4a4e705056a10a1610422728828b92bb7` | Dreamcast JP + patch EN ATEAM v1.0; 3 trilhas: T1 Mode1/300, T2 Audio/44700, T3 Mode1/504150; logical 1.344.324.096 B |
| `Capcom vs. SNK 2 - Millionaire Fighting 2001 (JP) (2001) (Versus Fighting) (CHD) (Dreamcast).chd` | 186.605.186 B | `52b37edf055882b4ea05f96be751b389006a961b` | Dreamcast JP "original" (zip baixado); T1 Mode1/450, T2 Audio/44550, T3 Mode1/504150; logical 1.344.333.888 B |

Cartão também tem `arcade/cvs2.zip` e `arcade/cvs2mf.zip` (8.333.788 B, 33 arquivos,
PIC `317-5078-com.pic`), mas **não tem CHD arcade** (gdl-0007a/0008).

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
  `shot_399.bmp` mostra a tela de créditos da equipe de tradução (ATEAM:
  Derek Pascarella, Duralumin, Jesuszilla, hasnopants, Tortita, Justin Gibbins,
  rob2d, Silentscope) — ou seja, o CHD do cartão é mesmo o patch EN.
- `refrun/cvs2.cfg` gerado com as 27 chaves comentadas (doc de settings).

## Ferramentas

- `chdman` 0.276, `unzip`, `7z` disponíveis na ideapad; `wine` também.
- `ryzen.local` acessível por SSH (x86_64, 8 núcleos, 13 GB) para builds pesados.
- ideapad sem multilib i386 (`gcc -m32` falha em link); build a partir das fontes
  exigirá `gcc-multilib`+SDL 32 bits (ou usar o binário oficial 0.9.7 como referência).
