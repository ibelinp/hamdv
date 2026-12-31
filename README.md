# HamDV

Digital voice for HF radio, on Windows, macOS and Linux.

**The goal of HamDV is to get new voice codecs and radio autoencoders to the amateur radio community quickly,
without having to wait for other software to add them.** When a new mode is ready, it goes in here, and you can
put it on the air with the radio and sound card you already use.

HamDV is a fork of [FreeDV GUI](https://github.com/freedv/freedv-gui). It keeps FreeDV's radio control, push-to-talk
and sound card handling, and adds more modes and a selector to switch between them.

![HamDV receiving NR6Q on 40 metres with RADE V2 N4IP](contrib/hamdv.png)

> [!NOTE]
> HamDV is new. Version 3.1 adds PACE V1, so reports about it from the air are very welcome.
> Please report what works and what doesn't under [Issues](https://github.com/ibelinp/hamdv/issues).

## Modes

| Mode | Audio range | Good for | Reported to |
|---|---|---|---|
| **[NORA V2](https://github.com/ibelinp/nora-vocoder)** | 1100 to 1900 Hz | weak signals, narrow space | HamDV map |
| **[NORA V1](https://github.com/ibelinp/nora-vocoder/blob/main/V1.md)** | 800 to 2200 Hz | talking to stations that only have NORA V1 | HamDV map |
| **[PACE V1](https://github.com/ibelinp/pace-vocoder)** | 1200 to 1800 Hz | the weakest signals, the narrowest space | HamDV map |
| **[MONDRIAN](https://github.com/ibelinp/mondrian-vocoder)** | 350 to 2650 Hz | better sound, when there's room and a good signal | HamDV map |
| **RADE V2** | set by FreeDV | talking to FreeDV stations | FreeDV Reporter |
| **[RADE V2 N4IP](https://github.com/ibelinp/RADE2-RX)** | set by FreeDV | the same, received with N4IP's neural receiver | FreeDV Reporter, as RADE V2 |

Both stations must use the same mode: the modes can't talk to each other. The two RADE V2 entries are the exception:
they send the same signal and only differ in how you hear others. NORA V2, NORA V1, PACE V1 and MONDRIAN also send your
callsign and grid square along with your voice.

Escher is not in the app yet.

## Reporting: who shows up where

> [!IMPORTANT]
> The HamDV site, [hamdv.rfcake.com](https://hamdv.rfcake.com), currently takes reports for **NORA, MONDRIAN, Escher
> and PACE only**. FreeDV modes, RADE V2 included, are not shown there: they belong on
> [FreeDV Reporter](https://qso.freedv.org).

The app picks the right site from the mode you're using. Reporting to the HamDV map is off until you turn it on, in
*Settings > Edit Settings > Reporting*, next to the FreeDV Reporter switch. While it's on, your callsign, grid square,
frequency, mode and status message are public.

## Getting it

**[Download the latest version](https://github.com/ibelinp/hamdv/releases/latest)** for Windows or Mac:

- **Windows** (the `.exe`): for PCs with an Intel or AMD processor. The installer isn't signed, so Windows may warn about it: click *More info*, then *Run anyway*.
- **Mac** (the `.dmg`): for Apple Silicon and Intel, with macOS 11 or later. Open it and drag HamDV to Applications.

For Linux there's no download yet, but you can [build it yourself](BUILDING.md).

HamDV can be installed next to FreeDV. It has its own settings, so set up your sound cards and radio the first time
you start it. To reuse FreeDV's, export them there with *Settings > Export Configuration* and open that
file in HamDV with *Settings > Use Configuration*.

## More

  * [User Manual](USER_MANUAL.md)
  * [Building HamDV](BUILDING.md)
  * [Adding a voice mode](src/vocoders/README.md)

## Credits and licence

HamDV is by Pieter Ibelings (N4IP). It is built on FreeDV GUI, created by David Witten KD0EAG and David Rowe VK5DGR
and maintained by Mooneer Salem K6AQ and David Rowe VK5DGR. HamDV isn't made or supported by the FreeDV project, so please bring
problems with it [here](https://github.com/ibelinp/hamdv/issues) and not to them.

FreeDV GUI's code is under the LGPL 2.1: see [COPYING](COPYING). NORA V2, NORA V1, PACE V1 and MONDRIAN are under the MIT licence, and the
RADE V2 N4IP receiver, which contains parts of RADE by David Rowe and Peter B Marks, is under the BSD 2-Clause licence: see
the `LICENSE` file in each one's folder under [src/vocoders](src/vocoders).
