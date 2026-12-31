# Yet Another Audio Editor

Alternative desktop clean-room à un éditeur audio propriétaire, sans code de Cool Edit Pro 2.

## Fonctionnalités audio

- import et export WAV PCM 16 bits, mono ou multicanal ;
- import et export MP3 mono ou stéréo via libmpg123 et libmp3lame ;
- affichage de la forme d’onde ;
- sélection à la souris, coupe, copie, collage et annulation/rétablissement ;
- fondu entrant, fondu sortant et normalisation.

L’encodage MP3 utilise un débit de 192 kbps. Le support MP3 est optionnel à la compilation.

## Fondation DAW

- interface sombre multitrack avec timeline et transport ;
- vue monopiste intégrée commutable avec la vue multipiste via le bouton **Vue monopiste / Vue multipiste**, affichée par défaut au démarrage, avec les menus, la barre d’outils et le transport communs visibles ;
- édition monopiste avec sélection, coupe, copie, collage, fondus et normalisation réglable avec une cible de **−3 dB par défaut** ; les actions de division/suppression de clips restent désactivées en monopiste ;
- pistes audio et MIDI, clips audio et notes MIDI dans le modèle de session ;
- import WAV/MP3 en arrière-plan avec forme d’onde mise en cache et résolution adaptative au zoom, sélection et déplacement des clips à la souris, y compris entre pistes audio ;
- division et suppression des clips via le menu contextuel, la touche Suppr ou la touche S à la tête de lecture ;
- annulation et rétablissement multi-niveaux des modifications de session, avec **Ctrl+Z** par défaut pour annuler ;
- rognage non destructif des bords et enveloppe de volume modifiable uniquement par clic sur sa ligne, avec glisser horizontal ou vertical des points sans croisement, niveau en dB au survol et application à la lecture ;
- sauvegarde du clip, du mixage ou de la sélection audio (zone choisie avec Maj + glisser), avec raccourcis modifiables dans les réglages ;
- contrôles de volume, panoramique, mute et solo par piste ;
- sélection des périphériques d’entrée et de sortie audio dans les réglages de l’application ;
- enregistrement audio depuis l’entrée sélectionnée et création d’un clip ;
- transport en bas de l’interface avec icônes, compteur de temps centré et VU-mètre vertical à droite ;
- barre d’outils audio avec icônes et infobulles pour importer, diviser, supprimer, exporter et ouvrir les réglages ;
- limiter avec seuil, ratio, attack, release et gain de makeup, préréglages modifiables et sauvegardables ;
- lecture audio multitrack via PortAudio avec mixage volume, panoramique, mute et solo ;
- boucle et déplacement de la tête de lecture.
- zoom de la timeline avec la molette dans la règle et déplacement de la tête de lecture au clic sur un clip ;
- réglages de l’application pour modifier les raccourcis clavier et choisir les périphériques audio ;

L’enregistrement audio temps réel est disponible via PortAudio : sélectionnez une entrée, cliquez sur **Enregistrer**, puis arrêtez pour créer un clip. Le début d’une prise bascule en vue multipiste, affiche la forme d’onde progressivement et fait défiler la timeline lorsque le curseur atteint le bord. L’édition MIDI interactive reste à venir. La vue monopiste est intégrée à la fenêtre principale et peut être activée avec le bouton **Vue monopiste**.

## Plugins VST3 (optionnel)

Le support VST3 utilise le SDK Steinberg officiel, sous licence MIT, qui doit être téléchargé et extracté localement ; il n’est pas inclus dans ce dépôt. Seuls les plugins de confiance doivent être chargés, car ce sont du code natif tiers.

Configurez le chemin du SDK lors de la configuration CMake :

```sh
cmake -S . -B build -DYAEE_ENABLE_VST3=ON -DVST3_SDK_PATH=/chemin/vers/vst3sdk
```

Sous MSYS2, utilisez un chemin Windows sur une seule ligne, par exemple `-DVST3_SDK_PATH=C:/Users/User/Documents/vst3sdk`.

Le menu **Plugins → Plugins VST3...** permet de scanner les dossiers standards ou un dossier choisi, de charger ou décharger un plugin et de modifier ses paramètres. Le bouton **Interface** ouvre la vue graphique native du plugin dans le dialogue ; **Paramètres** permet de revenir à la liste de ses contrôles. Le scan se fait en arrière-plan pour conserver une interface réactive. Le traitement hors ligne actuel prend en charge les effets VST3 mono ou stéréo avec une entrée audio et une sortie audio ; l’effet chargé est appliqué aux clips au démarrage de la lecture. Les configurations de bus plus complexes et les plugins VST2 ne sont pas pris en charge pour le moment.

## Compilation et tests

Prérequis : CMake 3.16 ou supérieur et compilateur C++17. Qt 6 ou Qt 5 est nécessaire uniquement pour l’interface graphique. Pour MP3, installez les en-têtes et bibliothèques de libmpg123 et libmp3lame, par exemple `libmpg123-dev` et `libmp3lame-dev` sous Debian/Ubuntu. Pour la sélection des périphériques audio, installez PortAudio, par exemple `portaudio19-dev` sous Debian/Ubuntu ou `mingw-w64-ucrt-x86_64-portaudio` sous MSYS2.

```sh
cmake -S . -B build -DYAEE_BUILD_GUI=ON -DYAEE_ENABLE_MP3=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/yet-another-audio-editor
```

Si Qt Widgets est absent, CMake configure le projet sans générer la cible de l’interface graphique. Si mpg123 ou LAME est absent, le support MP3 est désactivé. Si PortAudio est absent, la sélection des périphériques audio est désactivée. Dans tous les cas, le cœur audio, le modèle de session et leurs tests restent compilables.

## Utilisation

Dans la fenêtre DAW, importez un fichier WAV ou MP3 via **Fichier → Importer audio**, ajoutez des pistes audio ou MIDI, puis sélectionnez ou déplacez les clips sur la timeline. Les contrôles de mixage se trouvent dans les en-têtes de piste. La lecture utilise le périphérique de sortie sélectionné et mixe les pistes non mutées. Utilisez **Vue monopiste** pour éditer le clip sélectionné dans la vue intégrée, puis revenez à **Vue multipiste** pour appliquer vos modifications.
