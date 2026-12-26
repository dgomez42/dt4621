# DECtalk 4.62.1 with the DECtalk 4.60 engine

This is DECtalk 4.62.1 (the Fonix source tree), changed so that a build gives the classic DECtalk sound.
The 4.62.1 parts that make this version sound like itself are kept:

- the 4.62.1 ROM tables (formant targets, durations, amplitudes, loci) of every language;
- the 4.62.1 target and transition rules (`phsettar` with its smoothing, coarticulation and locus rules);
- the 4.62.1 API wrapper (`API`, `NT`, `KERNEL`): the same exports, ordinals and version answers.

The rest of the engine (`CMD`, `LTS`, `PH`, `VTM`, `INCLUDE`, `PROTOS`, `KERNEL/usa_init.c`) is now the DECtalk 4.60 engine with these changes:

- the 4.60 text parser (US English text normalization for states, ZIP codes, phone numbers, dates and units);
- 4.0 intonation in every language, with 4.0 timing (3.0 timing as an option);
- the voice definitions from the DECtalk user guide (Paul, Betty, Harry, Frank, Dennis, Kit, Ursula, Rita, Wendy),
  the same in every language, with each voice at its user-guide pitch;
- Digital phoneme entry (the 4.60 phoneme set and parsing, `[y]` accepted for `[yx]`), none of the later Fonix changes;
- singing tuned to A440 with smooth glides between notes;
- the breathiness (BR), laryngealization (LA) and baseline fall (BF) fixes;
- the classic Klatt vocal tract in every language, with an output limiter;
- head size that changes smoothly from 65 to 145: each voice keeps its own loudness at every head size, without clipping
  or squawks (formant bandwidths follow the formants, and formants near the top of the band are widened instead of
  dropped), while the default voices sound exactly as before;
- a speaking rate from 20 to 960 words a minute: the phonetics always work between 75 and 180, and faster or slower
  speech plays the same frames shorter or longer, so fast speech no longer slurs and slow speech adds no extra phrase
  breaks; pitch and formants stay the same and sung notes keep their length at any rate;
- no licence check: the DLL runs as soon as it is loaded.

French is not built: there is no DECtalk 4.60 French engine. The original Fonix tree, French included, is kept at
commit 453838b (the parent of the first DT460 commit).

## Building

On Linux x86_64 (or WSL, or Docker):

```
cd dapi/src
./build_dt460.sh                 # all languages, 11 kHz
./build_dt460.sh us --rate 10    # US English, 10 kHz
./build_dt460.sh us --timing 30  # 3.0 timing instead of 4.0
```

The script downloads llvm-mingw 20241119 once (checksum checked) and writes `out_dt460/<language>/<rate> kHz/dectalk.dll`
with the language's dictionary next to it. The same tree and toolchain give the same DLL, byte for byte.
Languages: `us`, `uk`, `sp` (Castilian), `la` (Latin American), `gr` (German).

The Visual C++ 6 project files (`devdtk43.dsp` and the rest), `Makefile` and `configure` still describe the original
Fonix engine and are not updated.

## Dictionaries

`dic_dt460/` has the dictionaries: `dtalk_us.dic` is an expanded American dictionary; the others are the DECtalk 4.60
dictionaries. The DLL loads `dtalk_us.dic` (or `dtalk_uk.dic`, `dtalk_sp.dic`, `dtalk_la.dic`, `dtalk_gr.dic`) from the
program's folder, or else from the DLL's own folder, so you can replace it with your own dictionary in the 4.60 format.

## Where the changes are

- `dapi/src/PH/p_xx_rom.c` and `dapi/src/PH/ph_setar_xx.c`: the 4.62.1 tables and transition rules, translated to the
  4.60 layout by `tools/dt460/regenerate.sh` from the originals (kept in `dapi/src/PH/original_4.62.1`).
- `dapi/src/API/ttsapi.c`, `API/Tts.h`, `NT/pipe.c`, `KERNEL/services.c`: small changes marked `DT499` so the 4.62.1
  wrapper works with the 4.60 engine (dictionary loading, 10 kHz output, standard C).
- `dapi/src/API/dt460front.c`: start-up finds the dictionary next to the DLL, the audio device stays open between
  utterances, American text normalization.
- `dapi/src/dectalk_dt460.def`, `dapi/src/build_dt460.sh`, `dapi/src/sources_dt460.txt`: the build.
- `nvda_dt460/`: the NVDA add-on (US English DLL). The DLL runs in `dthost.exe`, a small 32-bit helper, so the
  add-on works with 64-bit NVDA 2026 as well as 32-bit NVDA. `make_addon.sh` packs it.
