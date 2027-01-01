# HamDV

<p><a href="README.md"><img src="https://img.shields.io/badge/English-2b3240?style=for-the-badge" alt="English"></a>
<a href="README.es.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-2b3240?style=for-the-badge" alt="Español"></a>
<a href="README.pt-BR.md"><img src="https://img.shields.io/badge/Portugu%C3%AAs-3d6fb4?style=for-the-badge" alt="Português"></a>
<a href="README.fr.md"><img src="https://img.shields.io/badge/Fran%C3%A7ais-2b3240?style=for-the-badge" alt="Français"></a>
<a href="README.ja.md"><img src="https://img.shields.io/badge/%E6%97%A5%E6%9C%AC%E8%AA%9E-2b3240?style=for-the-badge" alt="日本語"></a></p>

Voz digital para rádio em HF, no Windows, macOS e Linux.

**O objetivo do HamDV é fazer com que novos codecs de voz e autocodificadores de rádio cheguem rapidamente aos radioamadores,
sem precisar esperar que outros programas os incluam.** Quando um novo modo fica pronto, ele entra aqui, e você pode
colocá-lo no ar com o rádio e a placa de som que já usa.

O HamDV é derivado do [FreeDV GUI](https://github.com/freedv/freedv-gui). Ele mantém do FreeDV o controle do rádio, o PTT
e o uso das placas de som, e acrescenta mais modos e um seletor para alternar entre eles.

<img src="contrib/hamdv-window.jpg" width="760" alt="HamDV recebendo NORA V1">

> [!NOTE]
> Novidade na 3.4.0: MONDRIAN lida melhor com os estalos de estática e remove portadoras fixas, PACE V1 tem menos cortes e, ao iniciar o modem, seu rádio fica na frequência em que está. Relatos de uso no ar são muito bem-vindos.
> Conte o que funciona e o que não funciona em [Issues](https://github.com/ibelinp/hamdv/issues). Você pode escrever em português.

## Modos

<img src="contrib/modes.pt-BR.jpg" width="600" alt="Largura de cada modo: PACE V1 600 Hz, NORA V2 800 Hz, RADE V2 820 Hz, NORA V1 1,4 kHz, MONDRIAN 2,3 kHz">

| Modo | Largura | Faixa de áudio | Ideal para | Aparece em |
|---|---|---|---|---|
| **[NORA V2](https://github.com/ibelinp/nora-vocoder)** | 800 Hz | 1100 a 1900 Hz | sinais fracos, pouco espaço | mapa do HamDV |
| **[NORA V1](https://github.com/ibelinp/nora-vocoder/blob/main/V1.md)** | 1,4 kHz | 800 a 2200 Hz | um som um pouco melhor que o V2, quando há espaço | mapa do HamDV |
| **[PACE V1](https://github.com/ibelinp/pace-vocoder)** | 600 Hz | 1200 a 1800 Hz | os sinais mais fracos, o menor espaço | mapa do HamDV |
| **[MONDRIAN](https://github.com/ibelinp/mondrian-vocoder)** | 2,3 kHz | 350 a 2650 Hz | melhor som, quando há espaço e um bom sinal | mapa do HamDV |
| **RADE V2** | 820 Hz | 1060 a 1880 Hz | falar com estações FreeDV | FreeDV Reporter |
| **[RADE V2 N4IP](https://github.com/ibelinp/RADE2-RX)** | 820 Hz | 1060 a 1880 Hz | o mesmo, recebido com o receptor neural do N4IP | FreeDV Reporter, como RADE V2 |
| **[ESCHER](https://github.com/ibelinp/escher-vocoder)** | FM | 400 a 2070 Hz | rádios FM em VHF e UHF; não transmite abaixo de 25 MHz | mapa do HamDV |

### Qual modo devo usar?

Isto é o que muitos operadores relatam do uso no ar:

- **NORA V2** oferece o melhor equilíbrio entre qualidade de voz, desempenho com desvanecimento (fading) e largura de banda. Comece por ele.
- **NORA V1** soa um pouco melhor e ocupa mais espaço.
- **MONDRIAN** é o destaque em qualidade de voz, mas precisa de sinais melhores.
- **PACE V1** é muito bom para sinais fracos quando há pouco desvanecimento seletivo.
- **RADE V2** é o modo comum, compartilhado com as estações FreeDV.
- **RADE V2 N4IP** faz o RADE V2 soar mais natural e funcionar com SNR mais baixa, graças ao receptor neural do N4IP. O que você transmite é igual nos dois.
- **ESCHER** é para rádios FM em VHF e UHF.

As duas estações precisam usar o mesmo modo: os modos não conversam entre si, e isso inclui NORA V1 e NORA V2. A exceção
são as duas opções de RADE V2: elas transmitem o mesmo sinal e só muda a forma como você recebe os outros. NORA V2, NORA V1, PACE V1, MONDRIAN e ESCHER
também enviam seu indicativo e seu grid locator junto com a voz.

## Mapas: quem aparece onde

> [!IMPORTANT]
> O site do HamDV, [hamdv.rfcake.com](https://hamdv.rfcake.com), mostra as estações em **todos os modos do programa, incluindo o RADE V2**.
> O [FreeDV Reporter](https://qso.freedv.org) mostra apenas o RADE V2. Cada um tem sua própria opção, e você pode usar os dois.

O envio de reportes para o mapa do HamDV fica desligado até você ligá-lo com o botão *HamDV* do quadro *Reporting* da janela
principal, abaixo do botão do FreeDV. Enquanto estiver ligado, seu indicativo, grid locator, frequência, modo e mensagem de status são
públicos. Se você já o tinha ligado, agora também aparece nesse mapa ao usar o RADE V2.

## Download

**[Baixe a versão mais recente](https://github.com/ibelinp/hamdv/releases/latest)** para Windows, Mac ou Linux:

- **Windows** (o arquivo `.exe`): para PCs com processador Intel ou AMD. O instalador não é assinado, então o Windows pode mostrar um aviso: clique em *Mais informações* e depois em *Executar assim mesmo*.
- **Mac** (o arquivo `.dmg`): para Apple Silicon e Intel, com macOS 11 ou mais recente. Abra-o e arraste o HamDV para Aplicativos.
- **Linux** (o arquivo `.AppImage`): `x86_64` para Intel ou AMD, `aarch64` para ARM de 64 bits. Dê permissão de execução com `chmod +x HamDV-*.AppImage` e abra-o. Você também pode [compilar por conta própria](BUILDING.md) (em inglês).

O HamDV pode ser instalado junto com o FreeDV. Ele tem suas próprias configurações, então ajuste as placas de som e o rádio na primeira vez
que abrir o programa. Para aproveitar as do FreeDV, exporte-as lá com *Settings > Export Configuration* e abra esse
arquivo no HamDV com *Settings > Use Configuration*.

## Mais informações (em inglês)

  * [Manual do usuário](USER_MANUAL.md)
  * [Como compilar o HamDV](BUILDING.md)
  * [Como adicionar um modo de voz](src/vocoders/README.md)

## Créditos e licença

O HamDV é de Pieter Ibelings (N4IP). Ele é baseado no FreeDV GUI, criado por David Witten KD0EAG e David Rowe VK5DGR
e mantido por Mooneer Salem K6AQ e David Rowe VK5DGR. O HamDV não é feito nem tem suporte do projeto FreeDV, então relate
os problemas [aqui](https://github.com/ibelinp/hamdv/issues), e não a eles.

O código do FreeDV GUI está sob a licença LGPL 2.1: veja [COPYING](COPYING). NORA V2, NORA V1, PACE V1 e MONDRIAN estão sob a licença MIT, e o
receptor RADE V2 N4IP, que contém partes do RADE de David Rowe e Peter B Marks, está sob a licença BSD de 2 cláusulas: veja
o arquivo `LICENSE` na pasta de cada um, em [src/vocoders](src/vocoders).

*Esta página é uma tradução. Se houver diferenças, vale a [versão em inglês](README.md).*
