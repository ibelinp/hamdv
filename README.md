# HamDV

<p><a href="README.md"><img src="https://img.shields.io/badge/English-3d6fb4?style=for-the-badge" alt="English"></a>
<a href="README.es.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-2b3240?style=for-the-badge" alt="Español"></a>
<a href="README.pt-BR.md"><img src="https://img.shields.io/badge/Portugu%C3%AAs-2b3240?style=for-the-badge" alt="Português"></a>
<a href="README.fr.md"><img src="https://img.shields.io/badge/Fran%C3%A7ais-2b3240?style=for-the-badge" alt="Français"></a>
<a href="README.ja.md"><img src="https://img.shields.io/badge/%E6%97%A5%E6%9C%AC%E8%AA%9E-2b3240?style=for-the-badge" alt="日本語"></a></p>

Digital voice for HF radio, on Windows, macOS and Linux.

**The goal of HamDV is to get new voice codecs and radio autoencoders to the amateur radio community quickly,
without having to wait for other software to add them.** When a new mode is ready, it goes in here, and you can
put it on the air with the radio and sound card you already use.

HamDV is a fork of [FreeDV GUI](https://github.com/freedv/freedv-gui). It keeps FreeDV's radio control, push-to-talk
and sound card handling, and adds more modes and a selector to switch between them.

<img src="contrib/hamdv-window.jpg" width="760" alt="HamDV receiving NORA V1">

> [!NOTE]
> New in 3.4.0: MONDRIAN copes better with static crashes and takes out steady carriers, PACE V1 has fewer dropouts, and Start leaves your radio's frequency alone. Reports from the air are very welcome.
> Please report what works and what doesn't under [Issues](https://github.com/ibelinp/hamdv/issues).

## Modes

<img src="contrib/modes.jpg" width="600" alt="How wide each mode is: PACE V1 600 Hz, NORA V2 800 Hz, RADE V2 820 Hz, NORA V1 1.4 kHz, MONDRIAN 2.3 kHz">

| Mode | Width | Audio range | Good for | Reported to |
|---|---|---|---|---|
| **[NORA V2](https://github.com/ibelinp/nora-vocoder)** | 800 Hz | 1100 to 1900 Hz | weak signals, narrow space | HamDV map |
| **[NORA V1](https://github.com/ibelinp/nora-vocoder/blob/main/V1.md)** | 1.4 kHz | 800 to 2200 Hz | slightly better sound than V2, when there's room | HamDV map |
| **[PACE V1](https://github.com/ibelinp/pace-vocoder)** | 600 Hz | 1200 to 1800 Hz | the weakest signals, the narrowest space | HamDV map |
| **[MONDRIAN](https://github.com/ibelinp/mondrian-vocoder)** | 2.3 kHz | 350 to 2650 Hz | better sound, when there's room and a good signal | HamDV map |
| **RADE V2** | 820 Hz | 1060 to 1880 Hz | talking to FreeDV stations | FreeDV Reporter |
| **[RADE V2 N4IP](https://github.com/ibelinp/RADE2-RX)** | 820 Hz | 1060 to 1880 Hz | the same, received with N4IP's neural receiver | FreeDV Reporter, as RADE V2 |
| **[ESCHER](https://github.com/ibelinp/escher-vocoder)** | FM | 400 to 2070 Hz | FM radios on VHF and UHF; not transmitted below 25 MHz | HamDV map |

### Which mode should I use?

This is what many operators report from the air:

- **NORA V2** is the best balance of voice quality, performance in fading and bandwidth. Start here.
- **NORA V1** sounds slightly better, and takes more room.
- **MONDRIAN** is the flagship for voice quality, but needs better signals.
- **PACE V1** is very good for weak signals when there's little selective fading.
- **RADE V2** is the common mode, shared with FreeDV stations.
- **RADE V2 N4IP** makes RADE V2 sound more natural and work at lower SNRs, with N4IP's neural receiver. What you transmit is the same for both.
- **ESCHER** is for FM radios on VHF and UHF.

Both stations must use the same mode: the modes can't talk to each other, and that includes NORA V1 and NORA V2. The two RADE V2 entries are the exception:
they send the same signal and only differ in how you hear others. NORA V2, NORA V1, PACE V1, MONDRIAN and ESCHER also send your
callsign and grid square along with your voice.

## Reporting: who shows up where

> [!IMPORTANT]
> The HamDV site, [hamdv.rfcake.com](https://hamdv.rfcake.com), shows stations using **every mode in the app, RADE V2 included**.
> [FreeDV Reporter](https://qso.freedv.org) shows RADE V2 only. Each has its own switch, and you can use both.

Reporting to the HamDV map is off until you turn it on with the *HamDV* button in the main window's *Reporting* box, below the
FreeDV one. While it's on, your callsign, grid square, frequency, mode and status message are public. If you already
had it on, you're now on that map while using RADE V2 too.

## Getting it

**[Download the latest version](https://github.com/ibelinp/hamdv/releases/latest)** for Windows, Mac or Linux:

- **Windows** (the `.exe`): for PCs with an Intel or AMD processor. The installer isn't signed, so Windows may warn about it: click *More info*, then *Run anyway*.
- **Mac** (the `.dmg`): for Apple Silicon and Intel, with macOS 11 or later. Open it and drag HamDV to Applications.
- **Linux** (the `.AppImage`): `x86_64` for Intel or AMD, `aarch64` for 64-bit ARM. Allow it to run with `chmod +x HamDV-*.AppImage`, then open it. You can also [build it yourself](BUILDING.md).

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
