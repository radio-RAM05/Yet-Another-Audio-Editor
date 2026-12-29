# Yet Another Audio Editor

Alternative desktop clean-room à un éditeur audio propriétaire, sans code de Cool Edit Pro 2.

## MVP prévu

- import et export WAV PCM 16 bits ;
- affichage de la forme d’onde ;
- sélection, coupe, copie, collage et annulation ;
- fondus et normalisation.

## Compilation

Prérequis : CMake 3.16 ou supérieur, compilateur C++17 et Qt 6 ou Qt 5.

```sh
cmake -S . -B build
cmake --build build
./build/yet-another-audio-editor
```

Si Qt Widgets est absent, CMake configure le projet sans générer la cible de l’interface graphique.
