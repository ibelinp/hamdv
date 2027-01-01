# HamDV

<p><a href="README.md"><img src="https://img.shields.io/badge/English-2b3240?style=for-the-badge" alt="English"></a>
<a href="README.es.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-2b3240?style=for-the-badge" alt="Español"></a>
<a href="README.pt-BR.md"><img src="https://img.shields.io/badge/Portugu%C3%AAs-2b3240?style=for-the-badge" alt="Português"></a>
<a href="README.fr.md"><img src="https://img.shields.io/badge/Fran%C3%A7ais-3d6fb4?style=for-the-badge" alt="Français"></a>
<a href="README.ja.md"><img src="https://img.shields.io/badge/%E6%97%A5%E6%9C%AC%E8%AA%9E-2b3240?style=for-the-badge" alt="日本語"></a></p>

Voix numérique pour la radio HF, sous Windows, macOS et Linux.

**Le but de HamDV est de mettre rapidement les nouveaux codecs vocaux et autoencodeurs radio à la disposition des radioamateurs,
sans devoir attendre que d'autres logiciels les intègrent.** Dès qu'un nouveau mode est prêt, il est ajouté ici, et vous pouvez
l'utiliser sur l'air avec l'émetteur-récepteur et la carte son que vous avez déjà.

HamDV est dérivé de [FreeDV GUI](https://github.com/freedv/freedv-gui). Il en conserve le contrôle de l'émetteur-récepteur, le PTT
et la gestion des cartes son, et ajoute d'autres modes ainsi qu'un sélecteur pour passer de l'un à l'autre.

<img src="contrib/hamdv-window.jpg" width="760" alt="HamDV en réception de NORA V1">

> [!NOTE]
> Nouveau dans la version 3.4.0 : MONDRIAN résiste mieux aux craquements dus aux orages et supprime les porteuses fixes, PACE V1 a moins de coupures et le démarrage du modem ne change plus la fréquence de votre radio. Vos retours d'essais sur l'air sont les bienvenus.
> Dites-nous ce qui marche et ce qui ne marche pas dans les [Issues](https://github.com/ibelinp/hamdv/issues). Vous pouvez écrire en français.

## Modes

<img src="contrib/modes.fr.jpg" width="600" alt="Largeur de chaque mode : PACE V1 600 Hz, NORA V2 800 Hz, RADE V2 820 Hz, NORA V1 1,4 kHz, MONDRIAN 2,3 kHz">

| Mode | Largeur | Plage audio | Idéal pour | Affiché sur |
|---|---|---|---|---|
| **[NORA V2](https://github.com/ibelinp/nora-vocoder)** | 800 Hz | 1100 à 1900 Hz | les signaux faibles, peu de place | carte HamDV |
| **[NORA V1](https://github.com/ibelinp/nora-vocoder/blob/main/V1.md)** | 1,4 kHz | 800 à 2200 Hz | un son légèrement meilleur que V2, avec de la place | carte HamDV |
| **[PACE V1](https://github.com/ibelinp/pace-vocoder)** | 600 Hz | 1200 à 1800 Hz | les signaux les plus faibles, le moins de place | carte HamDV |
| **[MONDRIAN](https://github.com/ibelinp/mondrian-vocoder)** | 2,3 kHz | 350 à 2650 Hz | un meilleur son, avec de la place et un bon signal | carte HamDV |
| **RADE V2** | 820 Hz | 1060 à 1880 Hz | parler avec les stations FreeDV | FreeDV Reporter |
| **[RADE V2 N4IP](https://github.com/ibelinp/RADE2-RX)** | 820 Hz | 1060 à 1880 Hz | la même chose, reçu avec le récepteur neuronal de N4IP | FreeDV Reporter, comme RADE V2 |
| **[ESCHER](https://github.com/ibelinp/escher-vocoder)** | FM | 400 à 2070 Hz | radios FM en VHF et UHF ; pas d'émission en dessous de 25 MHz | carte HamDV |

### Quel mode choisir ?

Voici ce que rapportent de nombreux opérateurs après leurs essais sur l'air :

- **NORA V2** offre le meilleur équilibre entre qualité de la voix, tenue face au fading et largeur de bande. Commencez par lui.
- **NORA V1** a un son légèrement meilleur et prend plus de place.
- **MONDRIAN** est le fleuron pour la qualité de la voix, mais demande de meilleurs signaux.
- **PACE V1** est très bon pour les signaux faibles quand il y a peu de fading sélectif.
- **RADE V2** est le mode commun, partagé avec les stations FreeDV.
- **RADE V2 N4IP** rend RADE V2 plus naturel et utilisable à des SNR plus bas, grâce au récepteur neuronal de N4IP. Ce que vous émettez est identique dans les deux cas.
- **ESCHER** est destiné aux radios FM en VHF et UHF.

Les deux stations doivent utiliser le même mode : les modes ne sont pas compatibles entre eux, y compris NORA V1 et NORA V2. Seule exception,
les deux entrées RADE V2 : elles émettent le même signal, et seule change la façon dont vous recevez les autres. NORA V2, NORA V1, PACE V1, MONDRIAN et ESCHER
envoient aussi votre indicatif et votre locator avec votre voix.

## Cartes : qui apparaît où

> [!IMPORTANT]
> Le site de HamDV, [hamdv.rfcake.com](https://hamdv.rfcake.com), affiche les stations dans **tous les modes du logiciel, y compris RADE V2**.
> [FreeDV Reporter](https://qso.freedv.org) n'affiche que RADE V2. Chacun a sa propre option, et vous pouvez utiliser les deux.

L'envoi de rapports à la carte HamDV est désactivé tant que vous ne l'activez pas avec le bouton *HamDV* du cadre *Reporting* de la
fenêtre principale, sous celui de FreeDV. Tant qu'il est activé, votre indicatif, votre locator, votre fréquence, votre mode et votre
message d'état sont publics. Si vous l'aviez déjà activé, vous apparaissez maintenant aussi sur cette carte en RADE V2.

## Téléchargement

**[Télécharger la dernière version](https://github.com/ibelinp/hamdv/releases/latest)** pour Windows, Mac ou Linux :

- **Windows** (le fichier `.exe`) : pour les PC à processeur Intel ou AMD. Le programme d'installation n'est pas signé, Windows peut donc afficher un avertissement : cliquez sur *Informations complémentaires*, puis sur *Exécuter quand même*.
- **Mac** (le fichier `.dmg`) : pour Apple Silicon et Intel, avec macOS 11 ou plus récent. Ouvrez-le et faites glisser HamDV dans Applications.
- **Linux** (le fichier `.AppImage`) : `x86_64` pour Intel ou AMD, `aarch64` pour ARM 64 bits. Rendez-le exécutable avec `chmod +x HamDV-*.AppImage`, puis ouvrez-le. Vous pouvez aussi [le compiler vous-même](BUILDING.md) (en anglais).

HamDV peut être installé à côté de FreeDV. Il a ses propres réglages : configurez donc vos cartes son et votre émetteur-récepteur au premier
démarrage. Pour reprendre ceux de FreeDV, exportez-les dans FreeDV avec *Settings > Export Configuration*, puis ouvrez ce
fichier dans HamDV avec *Settings > Use Configuration*.

## En savoir plus (en anglais)

  * [Manuel de l'utilisateur](USER_MANUAL.md)
  * [Compiler HamDV](BUILDING.md)
  * [Ajouter un mode vocal](src/vocoders/README.md)

## Crédits et licence

HamDV est réalisé par Pieter Ibelings (N4IP). Il est basé sur FreeDV GUI, créé par David Witten KD0EAG et David Rowe VK5DGR
et maintenu par Mooneer Salem K6AQ et David Rowe VK5DGR. Le projet FreeDV ne développe pas HamDV et n'en assure pas l'assistance : merci de signaler
les problèmes [ici](https://github.com/ibelinp/hamdv/issues), et non auprès de lui.

Le code de FreeDV GUI est sous licence LGPL 2.1 : voir [COPYING](COPYING). NORA V2, NORA V1, PACE V1 et MONDRIAN sont sous licence MIT, et le
récepteur RADE V2 N4IP, qui contient des parties de RADE par David Rowe et Peter B Marks, est sous licence BSD à 2 clauses : voir
le fichier `LICENSE` dans le dossier de chacun, sous [src/vocoders](src/vocoders).

*Cette page est une traduction. En cas de différence, la [version anglaise](README.md) fait foi.*
