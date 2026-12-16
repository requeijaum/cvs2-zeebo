# CvS2 DC assets — CHD extraction and first inventory

Status: initial inventory only; no asset files were changed or copied into Git.
All extracts stay on the SSD workspace.

## Inputs and extraction

- Source: `/media/rafaelfrequiao/SSD500/cvs2_data/cvs2_dc_ateam.chd`
  (SHA1 `7cb14fe4a4e705056a10a1610422728828b92bb7`, English-patched Dreamcast
  CHD).
- `chdman extractcd -i ... -o cvs2_dc_ateam.cue -sb` completed successfully
  into `/media/rafaelfrequiao/SSD500/cvs2_data/cvs2-gdi-extract/`.
- Result is CUE + split BIN, not a `.gdi` file. Track files:

| Track | CUE mode | Bytes | `file`/metadata |
|---|---|---:|---|
| 1 | MODE1/2352 | 352,800 | 150 raw sectors in the extracted BIN |
| 2 | AUDIO | 2,441,376 | CUE has INDEX 00 at 0 and INDEX 01 at 00:02:00 |
| 3 | MODE1/2352 | 1,185,760,800 | recognized as Sega Dreamcast disc, “CAPCOM VS. SNK 2 (ENGLISH)”, T1249M V1.001 |

`chdman` exposes `extractcd` as CUE/BIN; it does not emit GDI. Do not rename the
CUE to `.gdi`. A true GDI manifest needs its track-start/LBA and padding rules
cross-checked against the source metadata. The upstream DC reader uses
`HD_FIRST=45000` (`ports/port/dc/dc_image.c`), so the high-density track
position is a constraint when building or validating such a manifest.

There is already a loose-file extraction from the same CHD at
`/media/rafaelfrequiao/SSD500/cvs2_data/refrun/disc/`, produced by running the
Linux reference port. It has 635 immediate directory entries (630 root files +
5 subdirectories); a recursive count is 707 regular files including the CHD,
706 excluding it. The payload excluding the CHD is 226,902,473 B; the tree
including the CHD is 414,975,106 B. This corrects the older rough “635 files,
398 MB” note: 635 was the directory's immediate-entry count, not the recursive
file count.

- The upstream `dc_image_pack` function built `CVS2DISC.PAK` directly from the CHD
  (no GDI intermediary): 706 files, 221,584 KB, followed by its per-file CRC
  readback check. Artifact: `/media/rafaelfrequiao/SSD500/cvs2_data/cvs2-m1-pack/CVS2DISC.PAK`,
  SHA-256 `5b4893fb4f0bc40f3b915198d6e0f5b4330fea9d2582c0ff48bacd50f17a7ad3`.
- Independent pack audit found 706 entries, 45 index sectors, and `1ST_READ.BIN`
  at sector 110011 (2,387,249 bytes). Its extracted PAK bytes match the loose
  source file by SHA-256 (`1e1cf17211e290faf097b505bffe4cf0362ee42802bb4122a07a0b15cbffac20`).
- The earlier HLE probe compiled upstream `dc_board.c` and `dc_gd.c` unchanged
  and used the Brew `dc_image_*` adapter through `IFileMgr`; that path loaded
  `1ST_READ.BIN` into `HOST_RAM(0x0C010000)` (42 reads, 5 seeks, 2,387,249 bytes,
  FNV-1a32 `c8013fd9`) and passed GDFS checks. That GDFS/`dc_image_*` path is now
  retired from the Zeebo build. The current mem16 probe uses `cvs2_ifile_brew.c`
  (`IFileMgr`/`IFile` handles directly) plus `cvs2_dc_ifile.c` for `dc_gd_*`; it
  verified direct read/seek and the same 4096-byte image comparison. `board_start`
  remains a stub, so this validates storage and the boot read, not SH-4 execution.
- A separate host harness called the unmodified upstream `dc_image_mount`,
  `dc_image_file`, and `dc_image_read` on the same pack. It reported 706 files,
  LBA 155011 and 2,387,249 bytes; output matched the extracted file byte-for-byte.
  This independently validates the upstream reader on the host; the M0 probe above
  validates the BREW/IFileMgr adapter.

## File inventory (recursive; CHD excluded)

| Extension | Count | Bytes | Initial interpretation |
|---|---:|---:|---|
| `.BIN` | 627 | 210,155,027 | mixed game/data containers; classify by family and reader, not extension alone |
| `.PVR` | 20 | 4,306,904 | PVR textures |
| `.GIF` | 27 | 755,590 | GIF89a images (confirmed by `file`; examples under `DPSS` and `DPWWW`) |
| `.HTML` | 15 | 71,657 | HTML documents in `DPWWW` |
| `.DAT` | 5 | 148,480 | data/font assets; byte-level role still to map |
| `.DPS` | 3 | 131,103 | ASCII SGML-style configuration/data files (`file` recognition) |
| `.INI` | 2 | 46,914 | config/data; inspect before use |
| `.MID` | 1 | 45,986 | Standard MIDI format 1, 18 tracks (`DPWWW/BGM.MID`) |
| `.VMI` / `.VMS` | 1 each | 108 / 6,144 | `CVS2SAVE` VMU metadata/data candidates; validate via `dc_vmu.c` |
| `.SFD` | 1 | 5,754,880 | MPEG system-multiplexed trailer video |
| `.AFS` | 1 | 3,661,824 | starts with `AFS\0`; archive table still to map |
| `.MLT` | 1 | 1,781,696 | starts with `SMLT`; sound container table still to map |
| `.DRV` | 1 | 36,160 | opaque driver/data file (`file` reports generic data) |
The five directories are `DPETC`, `DPFONT`, `DPSS`, `DPTEX`, `DPWWW`.

## Confirmed sample signatures and port connection

- `ADX_ROLL.BIN`: `file` identifies CRI ADX ADPCM v3, standard ADX, 44,100 Hz;
  header begins `80 00`. `ports/port/dc/dc_adx.c` is the DC ADX
  player/decoder. Many `ADX_*.BIN` files appear in the disc tree.
- `0GDTEX.PVR`: PVR `PVRT`, 256×256 ARGB1555, twiddled with mipmaps.
- `DPTEX/VMSPART2.PVR`: PVR `GBIX` + `PVRT`, 512×512 ARGB4444, twiddled.
  The current PVR parser/texture path is in `ports/port/nl/nl_tex.c`
  and `ports/port/render/rd_gl1_tex.c`.
- `DPETC/VOICE.AFS`: starts with `AFS\0`; the exact table/record layout still
  needs to be tied to the game-side reader.
- `DPETC/DP2SOUND.MLT`: starts with `SMLT`; the MLT table layout still needs
  code-level confirmation.
- `DPWWW/TRAILER.SFD`: MPEG-1 system-multiplexed stream (`file` recognition).
- `src/system.c` has explicit file families and expected sizes for files such
  as `PL00PAK.BIN`, `PL00_TBL.BIN`, `PL00_HIT.BIN`, `EM00_DAT.BIN`, `DMxxPOL/TEX`,
  `DCxxPOL/TEX` and `ADX_*.BIN`. Use these tables and `dc_gd.c`'s read-ahead
  table to connect the inventory to game load points.

## Next asset-analysis gate

1. Cross-check every PVR/MIDI/ADX/AFS/MLT family against loader call sites and
   `src/system.c` size tables; separate resident startup assets from per-fight
   and per-stage streaming assets.
2. Decode a small representative set (one UI PVR, one character PAK/TEX pair,
   one stage POL/TEX pair) with upstream decoders; compare file sizes/header
   fields and make contact sheets only for decoded images, never commit raw game
   assets.
3. Medir a data working set/cache para uma luta DC. O payload de arquivos
   extraídos tem 226.902.473 B, além do CHD de 188.072.633 B; mantenha a imagem
   do disco em armazenamento, não no heap. Use `IFile`/PAK e buffers limitados.
4. Build a proper GDI manifest only after validating actual start sectors and
   pregap/padding semantics. Until then use the known-good CHD/CUE input or the
   already extracted `refrun/disc/` tree.
