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
- pistes audio et MIDI, clips audio et notes MIDI dans le modèle de session ;
- import WAV/MP3 dans une piste, sélection et déplacement des clips à la souris ;
- contrôles de volume, panoramique, mute et solo par piste ;
- sélection des périphériques d’entrée et de sortie audio via PortAudio ;
- enregistrement audio depuis l’entrée sélectionnée et création d’un clip ;
- transport en bas de l’interface avec icônes et VU-mètre vertical à droite ;
- lecture audio multitrack via PortAudio avec mixage volume, panoramique, mute et solo ;
- signature rythmique, boucle et déplacement de la tête de lecture.

L’enregistrement audio temps réel est disponible via PortAudio : sélectionnez une entrée, cliquez sur **Enregistrer**, puis arrêtez pour créer un clip. L’édition MIDI interactive reste à venir. L’ancien éditeur mono-piste reste accessible depuis le menu **Édition → Ouvrir l’éditeur audio...**.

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

Dans la fenêtre DAW, importez un fichier WAV ou MP3 via **Fichier → Importer audio**, ajoutez des pistes audio ou MIDI, puis sélectionnez ou déplacez les clips sur la timeline. Les contrôles de mixage se trouvent dans les en-têtes de piste. La lecture utilise le périphérique de sortie sélectionné et mixe les pistes non mutées. L’ancien éditeur mono-piste reste disponible via **Édition → Ouvrir l’éditeur audio...**.
