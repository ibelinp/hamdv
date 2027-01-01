# Voice modes

Each folder here is a digital voice mode of its own: its C source, its weights
and its tests, copied unchanged from where it's developed. Nothing is
downloaded when building. (RADE V2 isn't here: it's part of freedv-backend.)

| Mode | ID | Signal | Shown on | From |
|---|---|---|---|---|
| NORA V2 | `NORAV2` | 1100 to 1900 Hz | hamdv.rfcake.com | github.com/ibelinp/nora-vocoder |
| NORA V1 | `NORAV1` | 800 to 2200 Hz | hamdv.rfcake.com | github.com/ibelinp/nora-vocoder |
| PACE V1 | `PACEV1` | 1200 to 1800 Hz | hamdv.rfcake.com | github.com/ibelinp/pace-vocoder |
| MONDRIAN | `MONDRIAN1` | 350 to 2650 Hz | hamdv.rfcake.com | github.com/ibelinp/mondrian-vocoder |
| ESCHER | `ESCHER1` | 400 to 2070 Hz of an FM radio's audio | hamdv.rfcake.com | github.com/ibelinp/escher-vocoder |

`rade_v2_n4ip` is different: only a receiver, for RADE V2's signal, from
github.com/ibelinp/RADE2-RX. It's the mode `RADEV2N4IP`, which transmits with
RADE V2 itself, and is reported as `RADEV2` because that's what is on the air.
Its functions have the same names as those of RADE's library, so `names.h`
renames them while compiling; when updating it, add any new ones there. Such a
receiver is an `IRadeReceiver`, and set in `VoiceMode.cpp` in place of a codec.

## Adding a mode

1. Put its source in `src/vocoders/<mode>/` and its weights in
   `src/vocoders/<mode>/weights/`.
2. Write its `IVoiceCodec` (see `IVoiceCodec.h`). For a library with the same
   nine calls as NORA, PACE and MONDRIAN, copy `nora_v2/NoraV2Codec.cpp` and change
   the names and buffer sizes.
3. Declare how it's opened in `VoiceCodecs.h`.
4. Add a line for it in `VoiceMode.cpp`: ID, name, the site it's shown on, its
   colour on the HamDV map, what to say about it, its
   band and frame sizes.
5. Add a `freedv_add_vocoder()` line in `CMakeLists.txt`, and the mode to the
   list in `test/VoiceCodecStepTest.cpp`.

The mode selector, transmitting and receiving, the band's markings on the
plots, reporting and the installers then all include it.

What's needed of a mode: 16 kHz speech, 8 kHz modem audio, and no allocating,
locking or file access except when it's opened. What it sends once the operator
stops talking may take longer than a second (PACE's takes up to 1.8): it's then
handed to the radio in pieces, and the radio keeps transmitting until the last.

To move RADE V2 or any other mode to the other site, change its `Site` in
`VoiceMode.cpp`.
