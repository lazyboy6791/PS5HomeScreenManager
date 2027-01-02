<div align="center">

<img src="../assets/banner.png" alt="Home Screen Manager">

---

🇩🇪 [Deutsch](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_DE.md) · 🇬🇧 [English](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/README.md) · 🇪🇸 [Español](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_ES.md) ·  🇫🇷 **Français** · 🇮🇹 [Italiano](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_IT.md) · 🇧🇷 [Português](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_PT.md) · 🇹🇷 [Türkçe](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_TR.md)

---

**Il fait tout simplement tout sur l'écran d'accueil de votre PS5.**<br>
Créez des dossiers ; polices, thèmes, musique, avatars, icônes de vignettes,<br>fonds fixes et animés personnalisés ; réorganisez, renommez et masquez n'importe quelle vignette, et bien plus encore...

![Platform Playstation 5](https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&amp;logo=playstation)
![Tested on FW 13.60](https://img.shields.io/badge/tested-FW%2013.60-2ea44f)
![Version 2.6](https://img.shields.io/badge/version-2.6-7a4bf2)
![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-555)

</div>

---

<div align="center">
<details>
<summary><b>📸 Cliquez pour voir quelques captures d'écran 📸</b></summary>
<br>
<div align="left">
<b>Disposition du dossier "Grille 2x2"</b>
<img src="../assets/screenshot004.png" alt="Disposition du dossier Grille 2x2">
<br>
<b>Disposition du dossier "Grille 3x3"</b>
<img src="../assets/screenshot005.png" alt="Disposition du dossier Grille 3x3">
<br>
<b>Disposition du dossier "Vedette"</b>
<img src="../assets/screenshot002.png" alt="Disposition du dossier Vedette">
<br>
<b>Disposition du dossier "Pile"</b>
<img src="../assets/screenshot003.png" alt="Disposition du dossier Pile">
<br>
<b>Affichage Icônes dans un dossier ouvert</b>
<img src="../assets/screenshot006.png" alt="Affichage Icônes dans un dossier ouvert">
<br>
<b>Affichage Compacte dans un dossier ouvert</b>
<img src="../assets/screenshot007.png" alt="Affichage Compacte dans un dossier ouvert">
<br>
<b>Affichage Liste dans un dossier ouvert</b>
<img src="../assets/screenshot008.png" alt="Affichage Liste dans un dossier ouvert">
<br>
<b>Les vignettes PS Store, PS+ et Centre Bienvenue ouvrent ce que vous voulez</b>
<img src="../assets/screenshot001.png" alt="Les vignettes PS Store, PS+ et Centre Bienvenue ouvrent ce que vous voulez">
<br>
</details>
</div>
</div>

---

> [!IMPORTANT]
> Vos modifications de l'écran d'accueil restent en place même quand la PS5 n'est pas jailbreakée. Home Screen Manager les écrit dans la propre base de données de la console, elles survivent donc aux redémarrages. Certaines fonctions, comme l'ouverture des dossiers, ne marchent que si Home Screen Manager est chargé après le jailbreak, par l'autoload, un payload manager ou la vignette de l'onglet Multimédia. Plus de détails dans le [Guide d'installation](#installation-guide). Pour un meilleur confort, ouvrez le menu HSM depuis un PC ou un téléphone sur le même réseau que la PS5 à l'adresse `http://<PS5-IP>:9797`.

<a name="home-screen-manager-features"></a>
## Fonctions de Home Screen Manager

**RIEN N'EST JAMAIS SUPPRIMÉ ! UNE SAUVEGARDE DE TOUT EST FAITE ! CHAQUE MODIFICATION PEUT ÊTRE ANNULÉE !**

   - **[Guide d'installation](#requirements)**
   - **[Créez vos propres dossiers](#folders)**
   - **Renommer n'importe quelle vignette**
   - **Masquer n'importe quelle vignette**
   - **[Réorganiser les vignettes et les dossiers](#rearrange-tiles-and-folders)**
   - **Déplacer les vignettes d'un onglet à l'autre**
   - **Icônes personnalisées sur n'importe quelle vignette ou dossier**
   - **Lancer n'importe quel jeu ou application depuis le menu, sur PC ou téléphone**
   - **[Vignettes PS Store, PS+ et Centre Bienvenue personnalisées](#ps-store-ps-and-welcome-hub-tiles)**
   - **[Fonds personnalisés sur n'importe quelle vignette ou dossier](#wallpapers)**
   - **[Arrière-plans animés](#animated-backgrounds)**
   - **[Photo de profil personnalisée (avatar)](#profile-pictures)**
   - **[Musique d'accueil personnalisée](#home-screen-music)**
   - **[Police du système personnalisée](#system-font)**
   - **[Nettoyer les noms de jeux](#clean-up-game-names)**
   - **[Autoload silencieux](#start-up-options)**
   - **[Exporter et importer toutes vos personnalisations](#export--import)**
   - **[Application PlayStation 5](#playstation-5-app)**
   - **Mode clair et mode sombre**
   - **Menu en 7 langues**


<a name="requirements"></a>
## Prérequis

- Une PS5 jailbreakée (testé sur le firmware **13.60**)
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) et/ou [ShadowMount+](https://github.com/drakmor/ShadowMountPlus)
- `HomeScreenManager.elf` et/ou **PPSA979797.zip** depuis la page [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), le [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) ou le [Recomp Store](https://recompstore.com/game/SUB8268)


<a name="installation-guide"></a>
## Guide d'installation

Il y a 2 façons d'installer Home Screen Manager. Pour un meilleur résultat, utilisez les deux, mais vous devrez aussi les mettre à jour séparément.

**Méthode 1 :** lancez [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) sur la PlayStation 5 et ajoutez le dernier `HomeScreenManager.elf` de la page [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases) de l'une des façons suivantes :
   - **Dans Payload Manager :** allez dans **Settings > Multiple Payload Sources > Manage Sources**, ajoutez [cette URL](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/payloads.json) et téléchargez-le de là. Avec cette méthode, les mises à jour sont aussi trouvées.
   - **Téléphone ou PC :** sur le même réseau que la PS5, ouvrez `http://<PS5-IP>:8084`, allez dans **Get Payloads > Upload ELF Payload** et choisissez le fichier sur votre appareil.
   - **Clé USB :** copiez le fichier à la racine d'une clé exFAT ou FAT32, dans Payload Manager allez dans **Settings > Scan USB Payloads**, puis dans **Get Payloads > USB Storage > Copy to Internal**.
   - **FTP ou gestionnaire de fichiers :** copiez le fichier de votre appareil vers `/data/pldmgr/payloads/`.
   - Lancez **HomeScreenManager** depuis Payload Manager.
   - Le menu s'ouvre dans le navigateur de la PS5 et est aussi accessible depuis un PC ou un téléphone sur le même réseau que la PS5 à l'adresse `http://<PS5-IP>:9797`.
>  [!Note]
> Ajoutez HSM à l'autoloader de Payload Manager pour que ses fonctions soient toujours disponibles.
> - Dans Payload Manager, allez dans **Autoload > Add Item to Sequence** et choisissez **HomeScreenManager**.
> - Dans Home Screen Manager, ouvrez les **Options de démarrage** et choisissez **Silencieux au démarrage par Autoload**.
> - Dès lors, HSM démarre en silence en arrière-plan. Le menu reste accessible depuis un PC ou un téléphone sur le même réseau que la PS5 à l'adresse `http://<PS5-IP>:9797`, et le menu dans le navigateur de la PS5 reste accessible en relançant HSM depuis Payload Manager ou depuis la **vignette de l'onglet Multimédia**, comme décrit dans la **Méthode 2**.

**Méthode 2 :** installer une vignette dans l'onglet Multimédia de la PS5
   - Téléchargez le dernier **PPSA97979.zip** depuis la page [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), le [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) ou le [Recomp Store](https://recompstore.com/game/SUB8268)
   - Copiez le **dossier PPSA97979** décompressé dans `/data/homebrew/` sur votre PS5 par **FTP ou gestionnaire de fichiers**.
   - Une fois la copie finie, [ShadowMount+](https://github.com/drakmor/ShadowMountPlus) le détecte et **installe une vignette dans l'onglet Multimédia**
   - Cliquez sur la vignette et Home Screen Manager est chargé
   - Le menu s'ouvre dans le navigateur de la PS5 et est aussi accessible depuis un PC ou un téléphone sur le même réseau que la PS5 à l'adresse `http://<PS5-IP>:9797`.
>  [!IMPORTANT]
> Si vous n'utilisez que la méthode 2, vous devrez toujours lancer HSM à la main après le jailbreak pour utiliser ses fonctions.

<a name="getting-started"></a>
## Premiers pas

| Pour... | Faites ceci |
|---|---|
| Masquer une vignette | Trouvez-la avec la recherche ou les filtres d'onglet, puis appuyez sur **Masquer**. **Afficher** la fait revenir. |
| Créer un dossier | Appuyez sur **Créer un nouveau dossier**, donnez-lui un nom, choisissez un onglet et une couleur, touchez les jeux et appuyez sur **Enregistrer le dossier**. |
| Renommer une vignette, ou changer son image ou son fond | Appuyez sur **Modifier** à côté. |
| Lancer un jeu ou une application | Appuyez sur **Ouvrir**. Cela marche aussi pour les masqués. |
| Voir vos modifications | Le masquage et les dossiers apparaissent après avoir ouvert et fermé n'importe quel jeu, ou après un redémarrage. Les noms, images et fonds apparaissent après **Actualiser l'écran d'accueil maintenant**. |

<a name="the-menu"></a>
## Le menu

1. **Dossiers et vignettes**
2. **Options des dossiers et vignettes**
3. **Vignettes PS Store, PS+ et Centre Bienvenue**
4. **Fonds**
5. **Arrière-plans animés**
6. **Photos de profil**
7. **Musique de l'écran d'accueil**
8. **Police du système**
9. **Nettoyer les noms de jeux**
10. **Options de démarrage**
11. **Réglages de mise à jour**
12. **Exporter et importer**
13. **Paramètres avancés**

La liste **Langue** en haut, sous le bouton Mode clair, affiche le menu, les pages des dossiers et les notifications de la console en anglais, allemand, français, espagnol, portugais, italien ou turc. **Comme la console** (par défaut) suit la langue de la PS5 ; une langue sans liste s'affiche en anglais. Le journal reste en anglais.

<a name="folders"></a>
## Dossiers

Un dossier est une vignette de l'onglet **Jeux** ou **Multimédia**. Le sélectionner ouvre une page qui ressemble à la Bibliothèque de jeux : choisissez un jeu et il démarre.

- Les jeux d'un dossier sont masqués de l'écran d'accueil. Un jeu peut être dans plusieurs dossiers, et il reste masqué tant qu'il est dans l'un d'eux. Retirez-le de son dernier dossier et il revient, sauf si vous l'aviez masqué avant.
- Donnez une couleur au dossier (**Style PS5** est un mélange fixe des couleurs de l'anneau de surbrillance de la PS5), ou choisissez la case à damier pour **aucune couleur** (transparent).
- Utilisez les jeux comme image du dossier (cinq styles : Grille 2×2, Grille 3×3, Pile, Vedette, Unique), ou choisissez votre propre image et votre propre fond. Chaque image choisie ouvre d'abord une fenêtre de recadrage et de zoom.
- **Afficher des jeux au hasard sur la couverture du dossier**, **Couleur au hasard** et **Disposition au hasard** (dans l'éditeur de dossier, pour l'image automatique ; chacune peut être cochée seule) changent la couverture de temps en temps : d'autres jeux du dossier, une autre des douze couleurs unies, une autre disposition (Grille 2×2, Grille 3×3, Pile ou Vedette ; pas Unique). Elles changent quand le dossier est ouvert et quand un jeu démarre, au plus aussi souvent que **Changer toutes les** le permet (**Par défaut** : à chaque fois, ou de 5 à 120 minutes). Chaque jeu et chaque couleur est montré avant qu'un autre ne revienne, et la couleur et la disposition que vous avez choisies restent enregistrées pour quand vous décochez. La nouvelle couverture apparaît quand l'écran d'accueil se redessine, par exemple quand vous revenez d'un jeu. Avec votre propre image, les trois sont décochées et grisées. Un jeu qui n'est plus installé est retiré de la couverture tout seul (au démarrage de Home Screen Manager et à l'ouverture du dossier), au hasard ou non.
- Les applications web comme Payload Manager peuvent aussi aller dans les dossiers. En sélectionner une ouvre sa page.
- Si un autre jeu tourne, la page du dossier demande avant de le fermer.
- La croix directionnelle marche sur la page du dossier. Le premier jeu est en surbrillance à l'ouverture d'un dossier, la croix déplace la surbrillance et X lance le jeu en surbrillance. Bouger le pointeur reprend la main.
- La page du dossier affiche en haut l'image et le nom du dossier, une ligne avec le nombre, le bouton **Trier par** et le menu **Affichage** (**Icônes** avec les images, **Compacte** avec l'image et le titre sur une ligne, ou **Liste** avec seulement les titres) et à côté un menu pour les **Vignettes par ligne** (Icônes, 5 à 10, 6 par défaut) ou les **Colonnes** (Compacte et Liste, 1 à 3, 1 par défaut) ; vos choix sont mémorisés. Sous les jeux se trouve le lien **Modifier ce dossier dans Home Screen Manager**. Chacun peut être désactivé dans les **Options des dossiers**. **Couleur de surbrillance**, dans la ligne de **Trier par** sur la page du dossier, règle la couleur de la surbrillance autour du jeu sélectionné : **Style PS5** (par défaut, l'anneau animé qu'utilise la Bibliothèque de jeux de la PS5), blanc, or, bleu PlayStation ou l'une des couleurs de dossier.
- **Trier par** est un menu déroulant : Nom, Utilisés récemment ou Date d'installation, chacun ↑ ou ↓, ou **Personnalisé**, l'ordre défini dans l'éditeur de dossier (l'éditeur montre d'abord les jeux du dossier, avec ▲▼ pour les déplacer). Trier par, Affichage, Vignettes par rangée / Colonnes et Couleur de surbrillance sont gardés pour chaque dossier séparément, sur la console : ils sont les mêmes sur la PS5 et sur votre téléphone, et les sauvegardes les gardent. **Par défaut**, le premier choix de chaque menu, revient aux réglages de dossier par défaut. Déplacer des jeux avec ▲▼ dans l'éditeur met le dossier sur **Personnalisé** à l'enregistrement. **Utiliser aussi cette couleur comme couleur de fond à l'intérieur de ce dossier** (sous la couleur dans l'éditeur de dossier, pas pour Style PS5 ni sans couleur) donne au dossier ouvert un fond de la couleur du dossier, en mode sombre et clair.
- Un dossier reste dans l'onglet où il a été créé. L'onglet se choisit à la création ; la page de modification n'a pas de choix d'onglet. Pour avoir un dossier dans l'autre onglet, créez-en un nouveau là-bas.
- Ajouter une vignette passe par l'installateur de la console, ce qui prend en général environ 10 secondes, mais jusqu'à environ 100 secondes sur les firmwares récents. L'éditeur de dossier le signale au-dessus de ses boutons, le menu affiche **Création du dossier…** et attend, et Home Screen Manager continue de répondre pendant ce temps. Pendant l'installation, la console fait revenir les jeux masqués dans les dossiers ; Home Screen Manager masque chacun d'eux à nouveau tout de suite. Le dossier nouveau ou modifié apparaît sans redémarrage de l'écran d'accueil. Enregistrer un dossier sans rien changer ne fait rien et affiche **Rien n'a été modifié**.
- Modifier un dossier existant (nom, couleur, jeux, image) est écrit directement dans la base de données de l'écran d'accueil chaque fois que c'est possible, ce qui prend quelques secondes. Créer un dossier, changer son fond, ou un dossier dont la vignette ne peut pas être mise à jour ainsi, passent par l'installateur.

<a name="wallpapers"></a>
## Fonds

Ouvrez **Fonds** pour donner le même fond à de nombreux jeux d'un coup. Il montre d'abord ce qu'il va faire, fait une copie de la base de données de l'écran d'accueil (`app.db.before-bulk`) avant d'écrire quoi que ce soit, et redémarre l'écran d'accueil tout seul à la fin, avec un message et un compteur pendant le travail.

Choisissez une image (depuis une clé USB, votre téléphone ou PC, ou le dossier des images). Home Screen Manager la recadre en 16:9 à partir du centre, affiche le résultat avec des avertissements si elle est petite ou pas en 16:9, et liste chaque jeu avec une case à cocher et les boutons **Tout sélectionner** / **Ne rien sélectionner**. La liste est là dès que vous ouvrez la section, et rien n'est coché au départ. Les applications, dossiers et vignettes système qui peuvent avoir un fond sont aussi listés. Les jeux sans entrée de fond dans la base ne peuvent pas en avoir et sont ignorés, et les dossiers ne sont pas inclus. **Remplacer les fonds que j'ai déjà définis** est désactivé par défaut, pour que votre propre travail ne soit jamais défait par accident.

L'image est convertie une fois par format de fichier et le résultat est partagé entre les jeux (lié quand le disque le permet, copié sinon), donc une grande bibliothèque prend des secondes ou des minutes, pas des heures. Le journal indique combien de fichiers ont été liés et combien copiés. Si le stockage de la console est presque plein, la tâche s'arrête toute seule et ce qui est fait reste. **Utiliser l'original pour tout** remet chaque fond d'origine, avec le même message et le même compteur.

**Jeux sans entrée de fond.** Ils sont dans la liste normale comme les autres et reçoivent aussi votre image quand vous les cochez : HSM remplit leurs emplacements vides dans la base de données de l'écran d'accueil, au format qu'utilisent les autres vignettes au même endroit (le journal indique ce qu'il a trouvé et choisi). Ils portent la mention « jeu sans fond propre », car **Utiliser l'original** ne leur rend aucun fond. Les vignettes système (Bibliothèque de jeux, Galerie multimédia, etc.) ne sont pas incluses : l'écran d'accueil ne garde pas un fond qu'on leur donne.

**Dossiers.** Vos dossiers sont listés comme un groupe à part, non cochés au départ (**Tout sélectionner** les inclut). Une image va sur chaque dossier coché, et tous les dossiers sont enregistrés auprès de la console en une fois, c'est donc rapide. **Remplacer** et **Utiliser l'original** marchent aussi pour les dossiers.

**Vignettes système.** PlayStation Plus, PlayStation Store, TV et vidéo, Musique, Toutes les applications, Centre Bienvenue, Bibliothèque de jeux, Galerie multimédia, Bibliothèque d'applications, Share Play, Lecteur de disque, Disque non pris en charge et Remote Play (13 vignettes) peuvent aussi avoir un fond, une par une (**Modifier** à côté de la vignette) ou avec les autres. La console garde ces fonds comme fichiers dans `/system_ex/vsh_asset`, donc HSM y écrit son image dans le même type de fichier. La première fois qu'une vignette est modifiée, son fichier d'origine est copié dans `/data/homescreenmanager/sysbg`, et **Utiliser l'original** remet cette copie octet par octet (**Utiliser l'original pour tout** les couvre aussi). L'écran d'accueil affiche un nouveau fond après son redémarrage, et une modification de ces fichiers peut demander un redémarrage de la console sur certains firmwares.

**Fond par défaut.** Sous **Remplacer les fonds que j'ai déjà définis**, il y a une option de plus, **Changer le fond par défaut de la PS5**. C'est le fichier de fond principal de la console (`bg_hub_default.dds.zst`, à côté de ceux des vignettes système), l'image qu'affichent tous les jeux et applications sans fond propre, y compris ceux dont HSM ne peut pas remplir les entrées. Cochez-la et appuyez sur Appliquer pour y mettre votre image. Elle marche comme une vignette système : l'original est conservé, **Utiliser l'original pour la sélection** (option cochée) ou **Utiliser l'original pour tout** le remet octet par octet, et l'écran d'accueil peut avoir besoin d'un redémarrage pour l'afficher. Elle n'apparaît que si la console a ce fichier.

**Images des vignettes système.** L'image de PlayStation Store, PlayStation Plus, Bibliothèque de jeux, Bibliothèque d'applications, Galerie multimédia, Centre Bienvenue, TV et vidéo, Musique et Toutes les applications peut être changée dans l'éditeur comme celle d'un jeu (**Modifier** à côté de la vignette, seulement là, pas dans la modification groupée). Ces images sont des fichiers de la console (`icon0.png` dans le dossier propre de la vignette sous `/system_ex/rnps/apps`, ou sous `/mnt/rnps/apps` sur les firmwares qui gardent une copie active, utilisée en premier). La première fois qu'une vignette est modifiée, son fichier est copié dans `/data/homescreenmanager/sysicon`, et **Utiliser l'original pour la sélection** (option cochée) ou **Utiliser l'original pour tout** le remet octet par octet (**Utiliser l'original pour tout** les couvre aussi). L'écran d'accueil affiche une nouvelle image après son redémarrage.

<a name="animated-backgrounds"></a>
## Arrière-plans animés

**Arrière-plans animés** lit une vidéo comme arrière-plan de l'écran d'accueil. C'est [LiveShell](https://github.com/ZiZc3/LiveShell) de ZiZc3, intégré à Home Screen Manager (seulement les parties nécessaires, avec quelques modifications, voir `third_party/animated_backgrounds`), donc aucun payload séparé n'est nécessaire.

- **Vidéos.** Ajoute jusqu'à 20 vidéos MP4 de 300 Mo maximum chacune depuis une clé USB de la PS5 ou depuis ton téléphone ou ton PC. Chaque vidéo est vérifiée à l'ajout : jusqu'à 1080p (1920x1080), H.264 jusqu'au niveau 4.2 ou HEVC jusqu'au niveau 4.1, 8 bits 4:2:0, non fragmentée et non tronquée. Tout le reste est refusé avec la raison. Après un envoi, au moins 2 Go doivent rester libres sur la console. Les vidéos sont gardées dans `/data/homescreenmanager/animated_backgrounds/video`. Un dossier `/data/LiveShell` du vrai LiveShell n'est jamais touché.
- **Démarrage.** Coche **Afficher l'arrière-plan animé** pour au moins un utilisateur et appuie sur **Appliquer et activer l'arrière-plan**. Au démarrage de Home Screen Manager, l'arrière-plan animé rejoint l'écran d'accueil après le **Délai au démarrage** (Aucun, 1 à 10 secondes par secondes entières, ou 15 secondes à 5 minutes ; 1 minute par défaut). Il est confié au chargeur ELF sur le port 9021, comme un payload.
- **Utilisateurs.** Chaque utilisateur a un cadre. Décoche **Afficher l'arrière-plan animé** et cet utilisateur voit l'arrière-plan normal. Quand la vidéo au hasard est désactivée, chaque utilisateur peut avoir sa propre vidéo, lue quand il se connecte.
- **Vidéo au hasard** choisit une vidéo au hasard au démarrage de Home Screen Manager et à chaque redémarrage de l'écran d'accueil (aussi après le mode repos). Chaque utilisateur reçoit alors la vidéo au hasard.
- **Quand une vidéo se termine :** la relire, lire la vidéo suivante dans l'ordre ou lire la vidéo suivante au hasard (chaque vidéo une fois avant qu'une revienne).
- **Masquer dans les Paramètres** (activé par défaut) y affiche l'arrière-plan normal. **Masquer quand un jeu est ouvert en arrière-plan** laisse la vidéo désactivée tant qu'un jeu est suspendu. Pendant que tu joues, la vidéo s'arrête toujours.
- **Son de la vidéo** (0 à 100, 0 par défaut) : à 0, la musique de ton écran d'accueil joue. Au-dessus de 0, une vidéo avec du son joue son propre son et la musique de l'écran d'accueil s'arrête pendant sa lecture.
- **Assombrir** (0 à 80 %, 25 % par défaut) assombrit la vidéo. **Vignettage** (0 à 100 %, désactivé par défaut) assombrit ses bords.
- **Type d'arrière-plan :** **Vidéo** ou **Zoom sur les arrière-plans des jeux**. Avec le zoom, aucune vidéo n'est lue : quand vous sélectionnez une vignette sur l'écran d'accueil, son image d'arrière-plan (y compris une image mise par Home Screen Manager) zoome lentement en avant et en arrière, encore et encore. Une vignette sans image d'arrière-plan ne zoome pas. **Profondeur du zoom** (5 à 30 %, 10 % par défaut) et **Vitesse du zoom** (de 1, le plus lent, à 10, le plus rapide, 8 par défaut) se trouvent dans les propriétés de l'arrière-plan et changent aussitôt pendant le zoom. Les utilisateurs, le délai de démarrage, les deux options Masquer, assombrir et vignettage fonctionnent aussi pour le zoom.
- **Effet Ken Burns** est un troisième type d'arrière-plan : le même zoom, et l'image se déplace en plus dans une direction au hasard pour chaque vignette sélectionnée, jamais au point que son bord se voie. **Distance du panoramique** (50 à 100 %, 50 % par défaut) règle jusqu'où l'image se déplace ; **Vitesse du mouvement** règle la vitesse du panoramique et du zoom (c'est la vitesse du zoom) ; la profondeur du zoom est commune avec le zoom.
- **Votre propre fond d'écran pour le zoom et Ken Burns :** avec **Utiliser cet effet sur les fonds d'écran de vos jeux et applications**, l'effet joue sur l'image de la vignette sélectionnée ; avec **Utiliser cet effet sur vos propres fonds d'écran importés**, il joue sur une image à vous, quelle que soit la vignette sélectionnée, et démarre tout de suite (pas besoin de changer de vignette). Ajoutez jusqu'à 20 fonds d'écran avec **Choisir sur la clé USB de la PS5** ou **Parcourir cet appareil** (recadrés en 16:9 comme pour les fonds groupés, enregistrés en taille réelle) ; chaque utilisateur peut avoir le sien, ou cochez **Utiliser un fond d'écran au hasard, à chaque** : à chaque démarrage de Home Screen Manager et à chaque Appliquer, ou, avec une durée choisie (5 à 120 minutes), aussi au prochain lancement ou fermeture de jeu ou ouverture de dossier une fois la durée écoulée. **Utiliser l'original** remet l'effet sur les fonds d'écran de vos jeux et applications ; vos fonds d'écran restent dans la liste (chacun se supprime avec son ×).
- **Un effet au hasard, à chaque :** choisit un des effets (Ken Burns, vidéo, zoom) à chaque démarrage de Home Screen Manager et à chaque Appliquer, chacun une fois avant un nouveau tour et jamais le même deux fois de suite. Avec une durée choisie (5 à 120 minutes), le prochain lancement de jeu, la prochaine fermeture de jeu ou ouverture de dossier après cette durée apporte un autre effet. Avec le fond d'écran au hasard activé, un nouvel effet apporte aussi un nouveau fond d'écran, et sa durée repart de zéro.
- **Propriétés de l'arrière-plan** (son de la vidéo, assombrir et vignettage) changent aussitôt pendant la lecture de la vidéo et sont enregistrées toutes seules, sans bouton. Tant qu'aucune vidéo n'est lue, elles ne peuvent pas être déplacées.
- **Appliquer et activer l'arrière-plan** active l'arrière-plan animé, ou transmet les réglages modifiés à celui en cours sans redémarrer l'écran d'accueil. **Désactiver l'arrière-plan** l'arrête et redémarre l'écran d'accueil une fois. Tous les réglages restent, donc **Appliquer et activer l'arrière-plan** le réactive tel qu'il était.
- **Sécurité.** Il fonctionne dans l'écran d'accueil, ce qui en fait la partie la plus risquée de Home Screen Manager. Si l'écran d'accueil plante deux fois juste après son lancement, il s'arrête définitivement et tu reçois une notification. Si le vrai LiveShell est déjà lancé, Home Screen Manager ne lance pas le sien et le menu l'indique. Son propre journal détaillé est `/data/homescreenmanager/animated_backgrounds/liveshell.log`. Le journal de Home Screen Manager n'en reçoit que quelques lignes.

<a name="ps-store-ps-and-welcome-hub-tiles"></a>
## Vignettes PS Store, PS+ et Centre Bienvenue

Dans la section **Vignettes PS Store, PS+ et Centre Bienvenue**, les vignettes PlayStation Store, PlayStation Plus et Centre Bienvenue peuvent ouvrir autre chose : un lien de la liste, un lien que vous tapez (une page web ou un lien de console), ou **Ouvrir n'importe quelle application ou jeu installé sur votre console**, qui liste ce qui est installé pour que la vignette ouvre celui que vous choisissez. Une application qui n'ouvre qu'une page web (PS4Mount ou ShadowMount+, par exemple) est ouverte à sa propre adresse. La vignette prend le nom de ce qu'elle ouvre, et le menu affiche **S'ouvre comme …** avec ce nom. Appuyez sur **Appliquer** pour l'appliquer ; l'écran d'accueil s'actualise tout seul. Dans Dossiers et vignettes, ces trois vignettes ne gardent que leur image et leur fond : le nom vient de cette section, et elles ne peuvent pas être déplacées vers un autre onglet. Une vignette redirigée y apparaît avec son propre nom et ce qu'elle ouvre, par exemple « PlayStation Plus (ouvre Trophies) ».

- **Utiliser aussi son image** (à côté de la liste des applications et jeux) met aussi l'image de cette application ou de ce jeu sur la vignette. L'image est écrite dans le fichier d'image propre de la vignette, comme vous le remplaceriez à la main, donc la console ne peut pas remettre sa propre image pendant une installation. L'image propre de la vignette est conservée et revient quand la vignette ouvre autre chose ou récupère son propre lien.
- **Nettoyer le fond du PlayStation Store**, **Nettoyer le fond de PlayStation Plus** et **Nettoyer le fond du Centre Bienvenue** : chaque vignette a sa propre case, qui retire le message de connexion et le bouton de connexion de l'écran derrière cette vignette. Cela ne marche qu'avec un lien : choisissez un lien, cochez la case et appuyez sur **Appliquer**. Décochez-la et appuyez sur **Appliquer** pour le désactiver.
- **Afficher cette vignette sur l'écran d'accueil** (PlayStation Plus et Bienvenue) : une console qui ne s'est jamais connectée au PlayStation Network garde ces deux vignettes cachées. La vignette n'est affichée qu'avec un lien (Bienvenue : ou avec les widgets, voir plus bas) : choisir un lien coche la case tout seul, et revenir à aucun lien la décoche. **Appliquer** affiche alors la vignette avec son lien pour chaque utilisateur pour qui la console l'a. Une vignette n'est jamais ajoutée. Quand chaque utilisateur a déjà la vignette de la console elle-même, il n'y a pas de case et la vignette fonctionne comme celle du Store. Pour retirer une vignette affichée, appuyez sur **Utiliser l'original**, qui remet tout. Une vignette affichée est dans Dossiers et vignettes, l'éditeur et Fonds comme les autres, sans bouton **Masquer**. Quand la console n'a pas de lien de lancement pour la vignette, la section indique seulement **Cette vignette ne peut pas être affichée sur votre console** (avec **Utiliser l'original** si Home Screen Manager l'a affichée avant).
- **Bienvenue** peut être utilisée d'une de deux façons, pas les deux : le cadre **Rediriger la vignette** (un lien et le nettoyage, comme plus haut) ou le cadre **Widgets du Centre Bienvenue (FW 10.00 et plus)** avec **Afficher les widgets du Centre Bienvenue**, qui affiche la vignette avec le contenu du Centre Bienvenue. Choisir un lien grise le cadre des widgets, et cocher les widgets grise le cadre de redirection. Les widgets demandent un utilisateur activé et connecté (vraie ou fausse connexion, voir Activation du compte hors ligne) ; jusque-là le cadre est grisé. Un seul **Appliquer** et un seul **Utiliser l'original** valent pour les deux cadres. Tant que les widgets sont activés, les valeurs qu'écrit le [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) sont écrites aussi, et les valeurs propres de la vignette reviennent quand ils sont désactivés. Si la console change quelque chose, Home Screen Manager le réécrit et le journal l'indique.

La première fois qu'une vignette est modifiée, ce qu'elle contenait est enregistré, et **Utiliser l'original** (ou Tout annuler) remet le lien, le nom, l'image et le nettoyage, même si la vignette n'avait aucun lien. Si la console a réécrit son propre lien pendant que Home Screen Manager ne tournait pas, Home Screen Manager remet le vôtre au démarrage suivant. Cela modifie la propre base de données de la console : si une vignette ne s'ouvre plus, utilisez l'original. L'idée vient de [JailbreakStore]by maj0r (licence MIT).

<a name="offline-account-activation"></a>
## Activation du compte hors ligne

Dans les **Paramètres avancés**, **Activation du compte hors ligne** a un cadre par utilisateur, avec la photo de profil de l'utilisateur (ou la première lettre du nom) et son nom :

- **Activer le compte** : cochée, elle affiche **ID du compte :** avec l'ID qui sera écrit : celui de l'utilisateur s'il en a un, sinon un ID fait à partir du nom de l'utilisateur, comme le fait [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr). Il peut être modifié (16 caractères, 0-9 et a-f). **Activer** écrit trois valeurs dans le registre de la console (le numéro de compte, le type et les indicateurs). Certains jeux et applications traitent alors l'utilisateur comme un profil activé. Une fois actif, le cadre affiche **Compte actif** avec une coche jaune, l'ID est grisé et le bouton devient **Désactiver**, qui remet les valeurs propres de l'utilisateur. Un utilisateur que la console a activé elle-même est montré comme actif et laissé tel quel.
- **Fausse connexion** fait ce que fait la fausse connexion de ProsperoMgr, mais seulement dans les valeurs de cet utilisateur : les valeurs de connexion dans le registre et les deux fichiers `config.dat` et `np/auth.dat` dans le dossier de l'utilisateur. Elle demande le compte activé, et la console doit redémarrer ensuite. Une fois connecté, le cadre affiche **Connecté** et le bouton devient **Annuler la fausse connexion**, qui remet tout. Tant que l'utilisateur a une fausse connexion, **Désactiver** est grisé. Elle fonctionne pour tout compte actif, même activé en dehors de Home Screen Manager.
- Une fenêtre indique ce qui a été fait, et **Annuler tout ce que j'ai modifié** reprend aussi chaque activation et fausse connexion.

Activer un compte utilisateur change l'ID du compte, et les sauvegardes de jeux, surtout celles de la PS4, pourraient devenir inutilisables avec le nouvel ID. Désactiver remet l'ID d'origine, ou un outil de sauvegarde peut réécrire les sauvegardes avec le nouvel ID.

<a name="home-screen-music"></a>
## Musique de l'écran d'accueil

Joue votre propre morceau sur l'écran d'accueil. Dans la section **Musique de l'écran d'accueil**, choisissez un morceau WAV ou MP3 sur une clé USB ou envoyez-en un depuis l'appareil que vous utilisez (jusqu'à 100 Mo). Home Screen Manager le convertit lui-même au format musical de la console (ATRAC9), vous n'avez donc pas besoin de faire un fichier `.at9` :

- le niveau est automatiquement aligné sur la musique propre de la console, et un curseur de **volume** (environ -12 dB à +12 dB, 0 par défaut) le déplace à partir de là. Changer le volume implique de reconvertir le morceau ;
- les morceaux de plus de 5 minutes sont coupés à 5 minutes, puis la musique tourne en boucle (la limite est un nombre, `MUSIC_MAX_SECONDS`, dans `src/audioin.h`) ;
- les morceaux mono et stéréo sont utilisés tels quels ; un morceau avec plus de canaux est mixé en stéréo (les autres haut-parleurs restent muets) ;
- les extrémités sont adoucies brièvement pour que la boucle ne claque pas, un lecteur **Aperçu** joue le morceau choisi dans le menu (si le navigateur peut le lire), et le menu affiche le nom, la durée, s'il a été coupé et le niveau choisi, avec une barre de progression et un bouton **Annuler** ;
- le résultat est décodé à nouveau et comparé au morceau avant de remplacer quoi que ce soit ; si la vérification échoue, si la console passe en mode repos pendant la tâche ou si elle est annulée, le fichier de la console reste tel qu'il était.

Seul `/system_ex/vsh_asset/bgm_home.at9` est touché, aucune autre musique ni aucun autre son. La première fois, le fichier de la console est copié dans `/data/homescreenmanager/music`, et **Utiliser la musique d'origine** (et **Annuler tout ce que j'ai modifié**) le remet octet par octet. Si le fichier a été modifié par autre chose entre-temps (une mise à jour du firmware, un autre outil), il est laissé tel quel et le menu vous le dit. Si un autre outil, comme Prospero Themes, a changé la musique avant, l'« original » que garde HSM est le fichier de cet outil ; HSM ne peut pas le savoir. La nouvelle musique peut ne jouer qu'après un redémarrage de l'écran d'accueil ou de la console. Un jeu ou une application qui a sa propre musique joue cette musique quand vous le mettez en surbrillance ; la musique de l'écran d'accueil ne joue que sur les vignettes sans musique propre (c'est le comportement de la console, sans réglage). Testé sur le firmware 13.60 ; d'autres versions peuvent différer.

<a name="system-font"></a>
## Police du système

Changez la police avec laquelle toute la console affiche ses textes, dans la section *Police du système* du menu.

- **Polices fournies.** Dix polices sont incluses : Copperplate Gothic Bold, Black Ops One, Batman Forever Alternate, Mortal Kombat 4, Angry Birds, Shojumaru, Firecat, Distant Galaxy, God of War et Homoarakhn. Elles sont classées de A à Z, et chacune est affichée dans sa propre police.
- **Polices de la console.** Sony System Font Italic et Sony System Font Typewriter apparaissent dans la même liste quand tous leurs fichiers sont sur la console.
- **Votre propre police.** Ajoutez un fichier `.ttf` ou `.otf` en le choisissant sur une clé USB de la PS5 ou en l'envoyant depuis cet appareil (l'envoi est masqué dans le navigateur de la PS5). *Télécharger une collection de polices* récupère [font_collection.zip](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/assets/font_collection.zip) dans le dépôt HSM sur GitHub. Vos propres polices restent dans la liste jusqu'à ce que vous les retiriez.
- **Utiliser une police.** Choisissez une police et appuyez sur *Utiliser cette police*. La police utilisée est surlignée en or avec « Actuellement utilisé ». L'écran d'accueil s'actualise tout seul ensuite, ou attend si « Faire plusieurs modifications avant d'actualiser manuellement l'écran d'accueil » est activé.
- **Revenir en arrière.** *Utiliser la police d'origine* remet les polices de la console. *Annuler tout ce que j'ai modifié* le fait aussi.
- **Sécurité.**
  - Avant la première modification, HSM copie les quatre polices de la console (SST-Light, -Roman, -Medium, -Bold) et n'écrase jamais ces copies.
  - Les quatre nouveaux fichiers sont écrits en entier sous des noms temporaires et ne sont renommés à leur place que quand tous sont complets, donc une écriture ratée ne change rien.
  - Le disque des polices n'est accessible en écriture qu'à ce moment-là.
  - Après une modification, HSM surveille l'écran d'accueil pendant 30 secondes. S'il redémarre sans cesse ou reste absent, les polices d'origine sont remises automatiquement et le menu dit pourquoi.
  - Si une mise à jour du système a déjà rétabli les polices d'origine, les copies plus anciennes ne sont pas remises par-dessus.
- **Limites.** Les polices fournies n'ont été testées que sur une console réglée en anglais. Une police sans les caractères dont votre langue a besoin peut faire manquer des caractères ou n'afficher aucun texte ; *Utiliser la police d'origine* règle cela. Les fichiers de police peuvent peser jusqu'à 6 Mo.
- **Licences.** Seules Black Ops One et Shojumaru (SIL Open Font License 1.1) et Firecat (domaine public) sont clairement libres. Ce que dit chaque fichier est dans `third_party/fonts/NOTICE.txt`.

<a name="profile-pictures"></a>
## Photos de profil

La section **Photos de profil** change l'image de n'importe quel utilisateur de la console. Choisissez l'utilisateur, choisissez une image (envoyez-en une ou prenez-la sur une clé USB), recadrez-la en carré et enregistrez. Home Screen Manager écrit les quatre fichiers `avatar` que la console garde pour l'image (`avatar64.dds` à `avatar440.dds`) dans le dossier de cet utilisateur sous `/system_data/priv/cache/profile/`, et un `online.json` avec le nom d'utilisateur s'il n'y en a pas (les autres fichiers d'image de ce dossier sont seulement sauvegardés et remis par **Utiliser l'original**, jamais modifiés). Les fichiers propres de la console sont conservés la première fois ; **Utiliser l'original** les remet à l'identique, et **Tout annuler** le fait pour chaque utilisateur. La console affiche la nouvelle image quand l'écran d'accueil revient (la touche PlayStation dans un jeu, fermer un jeu) ; une actualisation ou un redémarrage le fait aussi. Pour un utilisateur connecté au PSN, la console peut écraser l'image à nouveau.

**Playlist de plusieurs photos de profil.** La partie basse de la section **Photos de profil** (**Playlist de plusieurs photos de profil**, avec la même disposition que l'image unique au-dessus) sert à ceci : **Ajouter à la liste** rassemble jusqu'à 12 images pour un utilisateur (une image recadrée va tout de suite dans la liste ; le × en retire une). Appuyez sur **Utiliser cette playlist** et, avec deux images ou plus dans la liste, Home Screen Manager en choisit une au hasard tout de suite, puis en écrit discrètement une autre (choisie au hasard : chaque image de la liste passe une fois avant qu'une revienne) au démarrage de Home Screen Manager et au lancement d'un jeu. La console affiche la nouvelle image quand l'écran d'accueil revient : la touche PlayStation dans le jeu, ou en le fermant. Aucun redémarrage n'est nécessaire. **Ne plus utiliser cette liste et utiliser la photo d'origine** (ou **Utiliser la photo d'origine** au-dessus) désactive cela, remet l'image propre de la console et garde la liste.

<a name="clean-up-game-names"></a>
## Nettoyer les noms de jeux

Ouvrez **Nettoyer les noms de jeux** pour ranger de nombreux noms d'un coup. Cochez les règles voulues : retirer &trade;, &reg; et &copy;, retirer les mentions de plateforme comme (PS4) et (PS5), nettoyer les espaces et **Corriger les majuscules**. Ajoutez vos propres mots et expressions à retirer, comme « Remastered », dans n'importe quelle langue, ou ajoutez une des suggestions d'un appui.

**Corriger les majuscules** change les noms entièrement en majuscules ou en minuscules : GOD OF WAR devient God of War. Dans un nom qui mélange les deux, il ne corrige que les mots de quatre majuscules ou plus (RESIDENT EVIL requiem devient Resident Evil Requiem) ; les mots en majuscules plus courts comme GTA ou NBA ne sont pas touchés. Les petits mots (a, an, and, as, at, but, by, for, in, nor, of, on, or, the, to, up, vs) restent en minuscules, sauf en premier ou dernier mot ou juste après deux-points ou un tiret. Les chiffres romains restent en majuscules, et les mots avec des chiffres restent tels qu'écrits. C'est désactivé tant que vous ne le cochez pas. Sous **Garder le nom tel quel**, vous listez les mots qui doivent garder les majuscules que vous écrivez, comme FIFA, NBA ou inFAMOUS (les suggestions sont à un appui, et vous pouvez taper les vôtres) ; l'orthographe de votre liste l'emporte. La liste affiche chaque nom qui changerait, l'ancien à côté du nouveau, avec **Tout sélectionner** et **Ne rien sélectionner**. Si deux jeux finissaient avec le même nom, vous recevez un avertissement et ils ne sont pas cochés. Les noms qui deviendraient vides ou dépasseraient 64 caractères sont ignorés.

**Noms que vous avez modifiés** liste chaque jeu dont le nom est modifié, avec l'original, une mention indiquant si c'est le nettoyage ou vous (à la main) qui l'avez changé, et un bouton **Utiliser l'original** pour chacun (celui-là revient toujours au nom propre de la console). Dans l'aperçu, un jeu que vous avez renommé à la main avant affiche « Renommé à la main auparavant », et il reste coché pour que vous puissiez le décocher.

**Utiliser les noms d'origine** n'annule que ce que le nettoyage a changé. Si le nettoyage avait rangé un nom que vous aviez donné à la main, vous récupérez votre propre nom. Cochez **Aussi les noms que j'ai modifiés à la main** à côté du bouton pour remettre chaque nom à l'original. Une ligne sous le bouton indique combien de noms il remettra. Une copie de la base de données est faite d'abord, et l'écran d'accueil redémarre tout seul une fois les noms enregistrés.

Les noms, images et fonds personnalisés restent en place : quand la PS5 réécrit le nom propre d'un jeu (elle le fait quand vous lancez le jeu), Home Screen Manager remet le vôtre en un instant.

<a name="start-up-options"></a>
## Options de démarrage

Les **Options de démarrage** décident de ce que fait Home Screen Manager à son démarrage : ouvrir le menu dans le navigateur de la PS5 ou simplement tourner en arrière-plan. Choisissez l'un des trois choix. Le menu affiche une courte explication sous celui sélectionné.

| Choix | Ce qui se passe |
|---|---|
| **Ouvrir le menu** | Le menu s'ouvre dans le navigateur de la PS5 à chaque démarrage de Home Screen Manager. |
| **Silencieux au démarrage par Autoload** | Le premier démarrage après l'allumage de la PS5 (lancé par Autoload) se fait en silence en arrière-plan. Relancer Home Screen Manager depuis Payload Manager, ou depuis sa vignette, ouvre le menu. |
| **Ne jamais ouvrir le menu** | Home Screen Manager fonctionne toujours en silence. Ouvrez le menu depuis un téléphone ou un PC à `http://<PS5-IP>:9797`, ou dans le navigateur de la PS5 à `http://127.0.0.1:9797`. |

Sous les trois choix, la case **Ne pas afficher la notification au démarrage de Home Screen Manager** désactive le message « Home Screen Manager est lancé » que la PS5 affiche à chaque démarrage, y compris au jailbreak. Les autres messages (comme un avis de mise à jour) ne sont pas concernés.

**Silencieux au démarrage par Autoload** est le meilleur choix si Home Screen Manager est dans votre liste Autoload. Vos dossiers, vignettes masquées, noms et images sont de toute façon appliqués à chaque démarrage, donc la console n'a pas besoin d'ouvrir un navigateur à chaque allumage.

<a name="export--import"></a>
## Exporter et importer

Ouvrez **Exporter et importer** dans le menu pour enregistrer dans un seul fichier tout ce que gère Home Screen Manager : vos dossiers (avec leurs images et fonds), les vignettes masquées, les noms, images et fonds personnalisés, l'ordre de l'écran d'accueil et les réglages. Vos jeux n'y sont pas.

- **Exporter sur une clé USB** écrit `HomeScreenManager-backup-<date>.zip` à la racine d'une clé. **Télécharger sur ce téléphone ou ce PC** y enregistre le même fichier.
- **Importer** lit une sauvegarde depuis une clé USB ou depuis votre téléphone ou PC, montre ce qu'elle contient et ne change rien avant votre confirmation. Les dossiers sont ajoutés à côté des vôtres, les vignettes masquées et les noms, images et fonds personnalisés sont restaurés, et votre ordre et vos réglages enregistrés sont remplacés par ceux de la sauvegarde. Les jeux non installés sont ignorés.
- La création des dossiers passe par l'installateur de la console, donc une importation peut prendre jusqu'à environ 10 minutes selon votre firmware. Le menu affiche un compteur et le dossier en cours, et l'écran d'accueil s'actualise tout seul à la fin.

<a name="playstation-5-app"></a>
## Application PlayStation 5

Le dossier `ps5app/` contient une petite application PS5 (title ID PPSA97979) qui lance Home Screen Manager et ouvre son menu, pour qu'il ait sa propre vignette sur l'écran d'accueil. C'est un paquet source : compilez-le sous Linux ou WSL avec `ps5app/build.sh` (voir `ps5app/README.txt`). Pour mettre à jour l'application, compilez et installez une nouvelle version.

<a name="names-pictures-and-backgrounds"></a>
## Noms, images et fonds

Appuyez sur **Modifier** à côté de n'importe quel jeu, application ou vignette système :

- **Nom :** tapez un nouveau nom, jusqu'à 64 caractères.
- **Image :** choisissez une image. Cochez **Garder les parties transparentes** pour garder les zones transparentes d'un PNG. Sinon, elles reçoivent un fond sombre.
- **Fond :** choisissez une image large. Home Screen Manager l'enregistre à la même taille et au même format que le fond propre du jeu, pour que l'écran d'accueil la lise de la même façon. L'enregistrement prend jusqu'à 10 secondes.

Chaque partie a un bouton **Utiliser l'original**. Les fichiers propres du jeu ne sont jamais touchés : Home Screen Manager ne change que ce qu'affiche l'écran d'accueil, et il enregistre chaque original d'abord.

<details>
<summary><b>Guide des images</b></summary>

<br>

**D'où viennent les images.** Home Screen Manager copie l'image qu'il utilise, vous pouvez donc débrancher la clé ensuite.

- **Clé USB :** mettez les images n'importe où sur la clé (jusqu'à quatre dossiers de profondeur), puis appuyez sur **Choisir sur la clé USB de la PS5**. Les captures d'écran PS5 apparaissent aussi.
- **Téléphone ou PC :** ouvrez le menu à `http://<PS5-IP>:9797` et utilisez le sélecteur de fichiers.
- **FTP :** mettez les images dans `/data/homescreenmanager/pictures`.

| | |
|---|---|
| Formats | PNG, JPG, BMP, GIF, TGA (jusqu'à 32 Mo). Convertissez d'abord HEIC et WebP en JPG. |
| Icônes | Carrées, 512&times;512 ou plus. Les autres formes sont recadrées à partir du centre. |
| Fonds | Larges, 16:9, idéalement 3840&times;2160. Les autres formes sont recadrées à partir du centre. |
| Photos de téléphone | Redressées automatiquement. |
| GIF | La première image est utilisée. Les vignettes de l'écran d'accueil ne peuvent pas lire d'animation. |

</details>

<a name="rearrange-tiles-and-folders"></a>
## Réorganiser les vignettes et les dossiers

La PS5 trie chaque onglet par jeu le plus récent et ne permet pas de réorganiser à la main. La liste de l'écran d'accueil montre vos vignettes dans ce même ordre, et vous permet de définir le vôtre à la place.

1. Utilisez les flèches **▲ / ▼** d'une vignette pour l'avancer ou la reculer dans son onglet (les vignettes masquées restent grisées à la fin).
2. Appuyez sur **Enregistrer l'ordre**, puis sur **Actualiser l'écran d'accueil maintenant**.
3. **Ordre automatique** revient au tri par récence de la PS5.

Comme la PS5 retrie par récence, Home Screen Manager réapplique votre ordre à chaque exécution, alors **ajoutez-le à Autoload** pour le garder. Tout est enregistré et entièrement réversible.

<a name="keep-folders-first"></a>
## Garder les dossiers en premier

Activez **Garder les dossiers en premier** (dans les **Options des dossiers et vignettes**) et vos dossiers restent aux premières places de leur onglet, devant tous les jeux et applications, même après avoir joué à autre chose. Les dossiers se réordonnent quand même entre eux : celui que vous ouvrez passe en tête des dossiers (si vous avez aussi un ordre enregistré, il passe en tête un instant plus tard, à la prochaine vérification de Home Screen Manager). Un jeu en cours reste devant les dossiers jusqu'à ce que vous le fermiez. Un jeu masqué (par exemple un jeu dans un dossier) reste aussi affiché pendant qu'il tourne, pour que vous puissiez le fermer depuis la rangée d'accueil, et il est masqué à nouveau après sa fermeture (**Afficher un jeu en cours** dans les **Options de masquage des vignettes** désactive cela). Home Screen Manager maintient cela tant qu'il tourne, alors **ajoutez-le à Autoload**. Désactivez l'option et l'ordre propre de la PS5 revient. Appuyez sur **Actualiser l'écran d'accueil maintenant** (ou ouvrez et fermez n'importe quel jeu) pour voir un changement.

**Autres applications qui modifient l'écran d'accueil.** Des applications comme PS4 Mount ou ShadowMountPlus réenregistrent des jeux, et la console réorganise alors les vignettes pendant leur travail : des dossiers peuvent apparaître dans l'onglet Multimédia et des jeux masqués peuvent apparaître un instant. Home Screen Manager attend que l'autre application ait fini (une vignette de dossier manquante n'est réinstallée qu'après 45 secondes d'absence et 30 secondes de calme de la base de données de l'écran d'accueil), puis remet tout en place tout seul. Il ne redémarre pas l'écran d'accueil, alors ouvrez et fermez n'importe quel jeu ou dossier pour le redessiner plus tôt.

<a name="renamed-from-home-hider"></a>
## Anciennement Home Hider

Ce projet s'appelait **Home Hider**. Au premier démarrage de la version renommée, il déplace son dossier de données de `/data/homehider` vers `/data/homescreenmanager` : il copie tout (réglages, sauvegarde d'origine de la base de données, images, journal), vérifie chaque fichier, et ne supprime l'ancien dossier qu'ensuite. En cas de problème, il continue avec l'ancien dossier et le signale dans le journal. Vos dossiers, vignettes masquées et réglages de mise à jour continuent de fonctionner. Les identifiants de vos vignettes de dossier (`HHFD…`) et les noms de code internes n'ont pas changé. Une entrée de Payload Manager ou d'Autoload qui s'appelle encore `HomeHider.elf` continue de marcher et est mise à jour sur place.

<a name="updating"></a>
## Mise à jour

Home Screen Manager ne se met pas à jour tout seul. Les **Réglages de mise à jour** du menu peuvent consulter GitHub (quand vous ouvrez cette section, et au démarrage si l'interrupteur de démarrage est activé) et affichent un avis quand une version plus récente existe. Pour mettre à jour, téléchargez la nouvelle version sur GitHub et chargez-la comme vous avez chargé la première (Payload Manager, ou l'application de `ps5app/`).

<a name="undo"></a>
## Annuler

| Pour annuler | Faites ceci |
|---|---|
| Une vignette | **Afficher**, ou **Modifier > Utiliser l'original…** |
| Tout ce que vous avez masqué | **Paramètres avancés > Afficher tout ce que j'ai masqué** |
| Tout ce que Home Screen Manager a modifié | **Paramètres avancés > Annuler tout ce que j'ai modifié**. Annule les dossiers, vignettes déplacées, l'ordre, les vignettes masquées, images, fonds et noms, et laisse le reste de la base de données tranquille |
| Toute la base de données (dernier recours) | **Paramètres avancés > Restaurer la sauvegarde d'origine**, puis redémarrez la PS5. Les jeux supprimés depuis la sauvegarde peuvent revenir sous forme de vignettes vides que seul Mode sans échec > Reconstruire la base de données retire |
| Sans le jailbreak | Mode sans échec > **Reconstruire la base de données** |

La sauvegarde de la base de données de l'écran d'accueil faite au premier lancement est gardée dans `/data/homescreenmanager/backup/app.db.original`.

<details>
<summary><b>Dépannage</b></summary>

<br>

| Problème | Solution |
|---|---|
| Une modification n'apparaît pas | Masquage et dossiers : ouvrez et fermez n'importe quel jeu, ou redémarrez. Noms, images et fonds : **Actualiser l'écran d'accueil maintenant**. |
| Un dossier affiche « connexion impossible » | Home Screen Manager ne tourne pas. Lancez-le, ou ajoutez-le à Autoload. |
| Une application web dans un dossier affiche « connexion impossible » | Le payload derrière (par exemple Payload Manager) ne tourne pas. |
| Le menu s'ouvre à l'Autoload | **Options de démarrage > Silencieux au démarrage par Autoload**. |
| « Choisir sur la clé USB de la PS5 » ne trouve rien | Utilisez exFAT ou FAT32, gardez les images à quatre dossiers maximum de la racine, et appuyez sur **Actualiser**. |
| Un fond « ne peut pas encore être écrit » | Ce jeu utilise un format de texture inhabituel. |
| « Le port 9797 est occupé » | Redémarrez la PS5 et relancez Home Screen Manager. |
| Autre chose | **Paramètres avancés > Diagnostic** affiche un journal de chaque étape et les listes des vignettes et dossiers qui ne sont pas des jeux, et **Télécharger le journal** l'enregistre dans un fichier texte. Joignez-le quand vous ouvrez un ticket. |

</details>

<details>
<summary><b>Questions</b></summary>

<br>

**Supprime-t-il quelque chose ?** Non. Les jeux masqués restent installés, et chaque valeur d'origine est enregistrée pour pouvoir être remise.

**Les modifications restent-elles sans le jailbreak ?** Oui. Seule une mise à jour du système ou Reconstruire la base de données peut les défaire, et Home Screen Manager les remet à sa prochaine exécution.

**Les GIF ou les fonds peuvent-ils être animés ?** Non. Les images des vignettes et les fonds sont des images fixes.

**Pourquoi la Bibliothèque de jeux et la Bibliothèque d'applications ne peuvent-elles pas être masquées ?** L'écran d'accueil ajoute lui-même ces deux vignettes.

**Puis-je l'utiliser depuis mon téléphone ?** Oui. Ouvrez `http://<PS5-IP>:9797` sur n'importe quel appareil du même réseau.

</details>

<a name="building-from-source"></a>
## Compiler depuis les sources

Voir [BUILDING.md](../BUILDING.md) (en anglais). Il couvre la compilation PS5, la suite de tests sur ordinateur (`make test`) et le fonctionnement des modifications de l'écran d'accueil.

<a name="credits"></a>
## Remerciements

- [HomeHider](https://github.com/Euphoric-Dev/HomeHider) par Euphoric-Dev : développeur du HomeHider d'origine sur lequel ce projet est basé
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) par John Törnblom
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) par itsPLK
- Recherches sur l'écran d'accueil : [PS5-TabShifter](https://github.com/xvvulcanvx/PS5-TabShifter), [psgfx](https://github.com/elripalda/psgfx), [PS5 Art Swap](https://github.com/griches/PS5_ArtSwap) et le [PS5 Developer Wiki](https://www.psdevwiki.com/ps5/Title_ID)
- [SQLite](https://sqlite.org) et [stb](https://github.com/nothings/stb) (domaine public)
- Musique de l'écran d'accueil : l'encodeur ATRAC9 est un portage en C de celui de [Prospero Themes](https://github.com/Darkatek7/ProsperoThemes) par Darkatek7 (GPL-3.0-or-later), lui-même portage de l'encodeur de [Blaze414](https://github.com/Blaze414/ps5-theme) (GPL-3.0-or-later), qui s'appuie sur [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) par Alex Barney (MIT). Les fichiers MP3 sont lus avec [minimp3](https://github.com/lieff/minimp3) par Lieff (CC0)
- [JailbreakStore](https://github.com/notmaj0r/JailbreakStore) (MIT) et [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) (GPL-3.0) par notmaj0r
- [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) par ghost1372 (MIT) pour les valeurs de la vignette Bienvenue
- Arrière-plans animés : [LiveShell](https://github.com/ZiZc3/LiveShell) par ZiZc3 (GPL-3.0), construit avec des parties d'[OnionHEN](https://github.com/aydencharles/onionHEN) (GPL-3.0)
- [PS5 Custom Tool Manager](https://github.com/NikoBellikJR31/PS5-Custom-Tool-Manager-) par NikoBellikJR31 pour avoir montré que le disque des polices peut être modifié
- [PS3 Ultimate Toolbox](https://github.com/DeViL303/PS3_Ultimate_Toolbox) par DeViL303 pour la collection de polices

<a name="license"></a>
## Licence

Copyright © 2026 lazyboy6791. Home Screen Manager est une version modifiée de [HomeHider](https://github.com/Euphoric-Dev/HomeHider) par Euphoric-Dev (GPL-3.0), modifiée et renommée en 2026.

Home Screen Manager est un logiciel libre sous la **GNU General Public License v3.0** (voir [LICENSE](../LICENSE)).

<div align="center">
<sub>Utilisation à vos risques. Home Screen Manager ne change que la disposition de l'écran d'accueil, garde des sauvegardes et peut annuler tout ce qu'il fait.</sub>
</div>
