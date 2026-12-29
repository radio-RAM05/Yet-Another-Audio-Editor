# Yet Another Audio Editor

Alternative desktop clean-room à un éditeur audio propriétaire, sans code de Cool Edit Pro 2.

## Fonctionnalités du MVP

- import et export WAV PCM 16 bits, mono ou multicanal ;
- affichage de la forme d’onde ;
- sélection à la souris, coupe, copie, collage et annulation/rétablissement ;
- fondu entrant, fondu sortant et normalisation ;
- cœur audio C++17 autonome, interface desktop Qt 6 ou Qt 5.

Seuls les fichiers WAV PCM 16 bits sont pris en charge pour le moment.

## Compilation et tests

Prérequis : CMake 3.16 ou supérieur et compilateur C++17. Qt 6 ou Qt 5 est nécessaire uniquement pour l’interface graphique.

```sh
cmake -S . -B build -DYAEE_BUILD_GUI=ON -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
./build/yet-another-audio-editor
```

Si Qt Widgets est absent, CMake configure le projet sans générer la cible de l’interface graphique, mais le cœur audio et ses tests restent compilables.

## Utilisation

Ouvrez un fichier WAV, tracez une sélection sur la forme d’onde, puis utilisez les menus Édition et Effets. Les opérations de coupe, collage, fondu et normalisation peuvent être annulées avec Ctrl+Z.
