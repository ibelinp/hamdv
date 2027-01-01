# HamDV

<p><a href="README.md"><img src="https://img.shields.io/badge/English-2b3240?style=for-the-badge" alt="English"></a>
<a href="README.es.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-3d6fb4?style=for-the-badge" alt="Español"></a>
<a href="README.pt-BR.md"><img src="https://img.shields.io/badge/Portugu%C3%AAs-2b3240?style=for-the-badge" alt="Português"></a>
<a href="README.fr.md"><img src="https://img.shields.io/badge/Fran%C3%A7ais-2b3240?style=for-the-badge" alt="Français"></a>
<a href="README.ja.md"><img src="https://img.shields.io/badge/%E6%97%A5%E6%9C%AC%E8%AA%9E-2b3240?style=for-the-badge" alt="日本語"></a></p>

Voz digital para radio HF, en Windows, macOS y Linux.

**El objetivo de HamDV es que los nuevos códecs de voz y autocodificadores de radio lleguen rápido a los radioaficionados,
sin tener que esperar a que otros programas los incorporen.** Cuando un modo nuevo está listo, se añade aquí, y puedes
usarlo en el aire con la radio y la tarjeta de sonido que ya tienes.

HamDV es una versión derivada de [FreeDV GUI](https://github.com/freedv/freedv-gui). Conserva de FreeDV el control de la radio, el PTT
y el manejo de las tarjetas de sonido, y añade más modos y un selector para cambiar entre ellos.

<img src="contrib/hamdv-window.jpg" width="760" alt="HamDV recibiendo NORA V1">

> [!NOTE]
> Novedad en 3.4.0: MONDRIAN aguanta mejor los chasquidos de estática y elimina las portadoras fijas, PACE V1 tiene menos cortes y al iniciar el módem tu radio se queda en su frecuencia. Los informes desde el aire son muy bienvenidos.
> Cuéntanos qué funciona y qué no en [Issues](https://github.com/ibelinp/hamdv/issues). Puedes escribir en español.

## Modos

<img src="contrib/modes.es.jpg" width="600" alt="Ancho de cada modo: PACE V1 600 Hz, NORA V2 800 Hz, RADE V2 820 Hz, NORA V1 1,4 kHz, MONDRIAN 2,3 kHz">

| Modo | Ancho | Rango de audio | Ideal para | Aparece en |
|---|---|---|---|---|
| **[NORA V2](https://github.com/ibelinp/nora-vocoder)** | 800 Hz | 1100 a 1900 Hz | señales débiles, poco espacio | mapa de HamDV |
| **[NORA V1](https://github.com/ibelinp/nora-vocoder/blob/main/V1.md)** | 1,4 kHz | 800 a 2200 Hz | un sonido algo mejor que V2, si hay espacio | mapa de HamDV |
| **[PACE V1](https://github.com/ibelinp/pace-vocoder)** | 600 Hz | 1200 a 1800 Hz | las señales más débiles, el menor espacio | mapa de HamDV |
| **[MONDRIAN](https://github.com/ibelinp/mondrian-vocoder)** | 2,3 kHz | 350 a 2650 Hz | mejor sonido, si hay espacio y buena señal | mapa de HamDV |
| **RADE V2** | 820 Hz | 1060 a 1880 Hz | hablar con estaciones FreeDV | FreeDV Reporter |
| **[RADE V2 N4IP](https://github.com/ibelinp/RADE2-RX)** | 820 Hz | 1060 a 1880 Hz | lo mismo, recibido con el receptor neuronal de N4IP | FreeDV Reporter, como RADE V2 |
| **[ESCHER](https://github.com/ibelinp/escher-vocoder)** | FM | 400 a 2070 Hz | radios de FM en VHF y UHF; no transmite por debajo de 25 MHz | mapa de HamDV |

### ¿Qué modo uso?

Esto es lo que cuentan muchos operadores desde el aire:

- **NORA V2** ofrece el mejor equilibrio entre calidad de voz, comportamiento con desvanecimiento (fading) y ancho de banda. Empieza por aquí.
- **NORA V1** suena un poco mejor y ocupa más espacio.
- **MONDRIAN** es el modo estrella en calidad de voz, pero necesita mejores señales.
- **PACE V1** es muy bueno con señales débiles cuando hay poco desvanecimiento selectivo.
- **RADE V2** es el modo común, compartido con las estaciones FreeDV.
- **RADE V2 N4IP** hace que RADE V2 suene más natural y funcione con una SNR más baja, gracias al receptor neuronal de N4IP. Lo que transmites es igual en los dos.
- **ESCHER** es para radios de FM en VHF y UHF.

Las dos estaciones deben usar el mismo modo: los modos no se entienden entre sí, y eso incluye a NORA V1 y NORA V2. La excepción
son las dos entradas de RADE V2: transmiten la misma señal y solo cambia cómo recibes a los demás. NORA V2, NORA V1, PACE V1, MONDRIAN y ESCHER
también envían tu indicativo y tu cuadrícula (grid) junto con la voz.

## Mapas: quién aparece dónde

> [!IMPORTANT]
> El sitio de HamDV, [hamdv.rfcake.com](https://hamdv.rfcake.com), muestra las estaciones en **todos los modos del programa, incluido RADE V2**.
> [FreeDV Reporter](https://qso.freedv.org) solo muestra RADE V2. Cada uno tiene su propio interruptor y puedes usar los dos.

El envío de informes al mapa de HamDV está desactivado hasta que lo actives con el botón *HamDV* del cuadro *Reporting* de la
ventana principal, debajo del de FreeDV. Mientras esté activado, tu indicativo, cuadrícula, frecuencia, modo y mensaje de estado son
públicos. Si ya lo tenías activado, ahora también apareces en ese mapa cuando usas RADE V2.

## Descarga

**[Descarga la última versión](https://github.com/ibelinp/hamdv/releases/latest)** para Windows, Mac o Linux:

- **Windows** (el archivo `.exe`): para PC con procesador Intel o AMD. El instalador no está firmado, así que Windows puede mostrar un aviso: haz clic en *Más información* y luego en *Ejecutar de todas formas*.
- **Mac** (el archivo `.dmg`): para Apple Silicon e Intel, con macOS 11 o posterior. Ábrelo y arrastra HamDV a Aplicaciones.
- **Linux** (el archivo `.AppImage`): `x86_64` para Intel o AMD, `aarch64` para ARM de 64 bits. Dale permiso de ejecución con `chmod +x HamDV-*.AppImage` y ábrelo. También puedes [compilarlo tú mismo](BUILDING.md) (en inglés).

HamDV se puede instalar junto a FreeDV. Tiene su propia configuración, así que ajusta las tarjetas de sonido y la radio la primera vez
que lo abras. Para aprovechar la de FreeDV, expórtala allí con *Settings > Export Configuration* y abre ese
archivo en HamDV con *Settings > Use Configuration*.

## Más información (en inglés)

  * [Manual del usuario](USER_MANUAL.md)
  * [Compilar HamDV](BUILDING.md)
  * [Añadir un modo de voz](src/vocoders/README.md)

## Créditos y licencia

HamDV es de Pieter Ibelings (N4IP). Está basado en FreeDV GUI, creado por David Witten KD0EAG y David Rowe VK5DGR
y mantenido por Mooneer Salem K6AQ y David Rowe VK5DGR. El proyecto FreeDV no hace HamDV ni le da soporte, así que comunica
los problemas [aquí](https://github.com/ibelinp/hamdv/issues) y no a ellos.

El código de FreeDV GUI tiene licencia LGPL 2.1: consulta [COPYING](COPYING). NORA V2, NORA V1, PACE V1 y MONDRIAN tienen licencia MIT, y el
receptor RADE V2 N4IP, que contiene partes de RADE de David Rowe y Peter B Marks, tiene licencia BSD de 2 cláusulas: consulta
el archivo `LICENSE` en la carpeta de cada uno, dentro de [src/vocoders](src/vocoders).

*Esta página es una traducción. Si algo no coincide, vale la [versión en inglés](README.md).*
