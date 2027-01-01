# HamDV

<p><a href="README.md"><img src="https://img.shields.io/badge/English-2b3240?style=for-the-badge" alt="English"></a>
<a href="README.es.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-2b3240?style=for-the-badge" alt="Español"></a>
<a href="README.pt-BR.md"><img src="https://img.shields.io/badge/Portugu%C3%AAs-2b3240?style=for-the-badge" alt="Português"></a>
<a href="README.fr.md"><img src="https://img.shields.io/badge/Fran%C3%A7ais-2b3240?style=for-the-badge" alt="Français"></a>
<a href="README.ja.md"><img src="https://img.shields.io/badge/%E6%97%A5%E6%9C%AC%E8%AA%9E-3d6fb4?style=for-the-badge" alt="日本語"></a></p>

HF帯のためのデジタル音声通信ソフトです。Windows、macOS、Linuxで動作します。

**HamDVの目的は、新しい音声コーデックや無線オートエンコーダーを、他のソフトウェアの対応を待たずに、
いち早くアマチュア無線家に届けることです。** 新しいモードは完成次第HamDVに追加され、
今お使いの無線機とサウンドカードでそのまま運用できます。

HamDVは[FreeDV GUI](https://github.com/freedv/freedv-gui)から派生したソフトです。リグコントロール、PTT、サウンドカードの扱いは
FreeDVのものを引き継ぎ、モードと、モードを切り替えるボタンを追加しています。

<img src="contrib/hamdv-window.jpg" width="760" alt="NORA V1を受信中のHamDV">

> [!NOTE]
> 3.4.0の新機能：MONDRIANが空電ノイズに強くなり、固定キャリアを自動で除去。PACE V1は音切れが減少。モデムを開始しても無線機の周波数は変わりません。運用レポートをお待ちしています。
> 動作状況や不具合は[Issues](https://github.com/ibelinp/hamdv/issues)へお寄せください。日本語でもかまいません。

## モード

<img src="contrib/modes.ja.jpg" width="600" alt="各モードの帯域幅：PACE V1 600 Hz、NORA V2 800 Hz、RADE V2 820 Hz、NORA V1 1.4 kHz、MONDRIAN 2.3 kHz">

| モード | 帯域幅 | 音声周波数の範囲 | 適した用途 | 表示される場所 |
|---|---|---|---|---|
| **[NORA V2](https://github.com/ibelinp/nora-vocoder)** | 800 Hz | 1100～1900 Hz | 弱い信号、狭い帯域 | HamDVマップ |
| **[NORA V1](https://github.com/ibelinp/nora-vocoder/blob/main/V1.md)** | 1.4 kHz | 800～2200 Hz | 帯域に余裕があるときの、V2より少し良い音質 | HamDVマップ |
| **[PACE V1](https://github.com/ibelinp/pace-vocoder)** | 600 Hz | 1200～1800 Hz | 最も弱い信号、最も狭い帯域 | HamDVマップ |
| **[MONDRIAN](https://github.com/ibelinp/mondrian-vocoder)** | 2.3 kHz | 350～2650 Hz | 帯域に余裕があり信号が良好なときの、より良い音質 | HamDVマップ |
| **RADE V2** | 820 Hz | 1060～1880 Hz | FreeDV局との交信 | FreeDV Reporter |
| **[RADE V2 N4IP](https://github.com/ibelinp/RADE2-RX)** | 820 Hz | 1060～1880 Hz | 同上（N4IPのニューラル受信機で受信） | FreeDV Reporter（RADE V2として） |
| **[ESCHER](https://github.com/ibelinp/escher-vocoder)** | FM | 400～2070 Hz | VHF・UHFのFM無線機（25 MHz未満では送信しません） | HamDVマップ |

### どのモードを使えばよいですか？

多くの運用者から寄せられたレポートによると、次のような傾向があります。

- **NORA V2**：音質、フェージングへの強さ、帯域幅のバランスが最も優れています。まずはこのモードをお試しください。
- **NORA V1**：音質はV2より少し良く、帯域幅は広くなります。
- **MONDRIAN**：音質を最も重視したフラッグシップモードですが、より良好な信号が必要です。
- **PACE V1**：選択性フェージングが少ない環境で、弱い信号にとても強いモードです。
- **RADE V2**：FreeDV局と共通の、広く使われているモードです。
- **RADE V2 N4IP**：N4IPのニューラル受信機により、RADE V2がより自然な音になり、より低いSNRでも受信できます。送信する信号はどちらも同じです。
- **ESCHER**：VHF・UHFのFM無線機用のモードです。

交信する両局が同じモードを使う必要があります。異なるモードどうしでは交信できません。NORA V1とNORA V2の間でも交信できません。
例外は2つのRADE V2です。送信する信号は同じで、受信の方法だけが異なります。
NORA V2、NORA V1、PACE V1、MONDRIAN、ESCHERでは、音声と一緒にコールサインとグリッドロケーターも送信されます。

## レポート：どの局がどこに表示されるか

> [!IMPORTANT]
> HamDVのサイト[hamdv.rfcake.com](https://hamdv.rfcake.com)には、**RADE V2を含む、このアプリのすべてのモード**の局が表示されます。
> [FreeDV Reporter](https://qso.freedv.org)に表示されるのはRADE V2だけです。それぞれ別のスイッチがあり、両方使うこともできます。

HamDVマップへのレポートは初期状態ではオフです。メイン画面の*Reporting*欄にある*HamDV*ボタン（FreeDVのボタンの下）でオンにできます。
オンの間は、コールサイン、グリッドロケーター、周波数、モード、ステータスメッセージが公開されます。
すでにオンにしている場合は、RADE V2の使用中もこのマップに表示されるようになります。

## ダウンロード

**[最新版をダウンロード](https://github.com/ibelinp/hamdv/releases/latest)**（Windows / Mac / Linux）

- **Windows**（`.exe`）：IntelまたはAMDのプロセッサーを搭載したPC用です。インストーラーは署名されていないため、Windowsの警告が表示されることがあります。その場合は「詳細情報」をクリックし、「実行」を選んでください。
- **Mac**（`.dmg`）：AppleシリコンとIntelの両方に対応し、macOS 11以降で動作します。ファイルを開き、HamDVを「アプリケーション」にドラッグしてください。
- **Linux**（`.AppImage`）：IntelまたはAMDは`x86_64`、64ビットARMは`aarch64`です。`chmod +x HamDV-*.AppImage`で実行を許可してから開いてください。[ご自身でビルド](BUILDING.md)することもできます（英語）。

HamDVはFreeDVと同じPCにインストールできます。設定は別々に保存されるので、初回起動時にサウンドカードと無線機を設定してください。
FreeDVの設定を使うには、FreeDVの*Settings > Export Configuration*で書き出し、そのファイルをHamDVの*Settings > Use Configuration*で開きます。

## 詳しい情報（英語）

  * [ユーザーマニュアル](USER_MANUAL.md)
  * [HamDVのビルド方法](BUILDING.md)
  * [音声モードの追加方法](src/vocoders/README.md)

## クレジットとライセンス

HamDVの作者はPieter Ibelings（N4IP）です。David Witten KD0EAGとDavid Rowe VK5DGRが作成し、
Mooneer Salem K6AQとDavid Rowe VK5DGRが保守しているFreeDV GUIを基にしています。HamDVはFreeDVプロジェクトが制作・サポートするものではありません。
不具合はFreeDVではなく、[こちら](https://github.com/ibelinp/hamdv/issues)へご連絡ください。

FreeDV GUIのコードはLGPL 2.1です（[COPYING](COPYING)を参照）。NORA V2、NORA V1、PACE V1、MONDRIANはMITライセンスです。
RADE V2 N4IP受信機は、David RoweとPeter B MarksによるRADEの一部を含み、BSD 2-Clauseライセンスです。
詳しくは[src/vocoders](src/vocoders)内の各フォルダーにある`LICENSE`をご覧ください。

*このページは翻訳です。内容が異なる場合は[英語版](README.md)が優先されます。*
