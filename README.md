# Yet Another Audio Editor

Alternative desktop clean-room à un éditeur audio propriétaire, sans code de Cool Edit Pro 2.

## Fonctionnalités du MVP

- import et export WAV PCM 16 bits, mono ou multicanal ;
- import et export MP3 mono ou stéréo via libmpg123 et libmp3lame ;
- affichage de la forme d’onde ;
- sélection à la souris, coupe, copie, collage et annulation/rétablissement ;
- fondu entrant, fondu sortant et normalisation ;
- cœur audio C++17 autonome, interface desktop Qt 6 ou Qt 5.

L’encodage MP3 utilise un débit de 192 kbps. Le support MP3 est optionnel à la compilation.

## Compilation et tests

Prérequis : CMake 3.16 ou supérieur et compilateur C++17. Qt 6 ou Qt 5 est nécessaire uniquement pour l’interface graphique. Pour MP3, installez les en-têtes et bibliothèques de libmpg123 et libmp3lame, par exemple `libmpg123-dev` et `libmp3lame-dev` sous Debian/Ubuntu.

```sh
cmake -S . -B build -DYAEE_BUILD_GUI=ON -DYAEE_ENABLE_MP3=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/yet-another-audio-editor
```

Si Qt Widgets est absent, CMake configure le projet sans générer la cible de l’interface graphique. Si mpg123 ou LAME est absent, le support MP3 est désactivé. Dans les deux cas, le cœur audio et ses tests restent compilables.

## Utilisation

Ouvrez un fichier WAV ou MP3, tracez une sélection sur la forme d’onde, puis utilisez les menus Édition et Effets. À l’enregistrement, choisissez le format WAV ou MP3. Les opérations de coupe, collage, fondu et normalisation peuvent être annulées avec Ctrl+Z.
