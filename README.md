# Tame

Limiteur d'aigus pour le mastering, par Dietcoke audio. VST3 (Windows, macOS) et AU (macOS).

Tame baisse le sustain des aigus fatigants (sibilantes, hats, cymbales) en laissant passer leur attaque.
C'est un EQ dynamique (shelf du 1er ordre ou cloche) : sous le seuil, la sortie est identique à l'entrée.

- **Seuil** : niveau des aigus à partir duquel la réduction commence (genou doux de 6 dB, ratio 8:1).
- **Réduction max** : les aigus ne sont jamais baissés de plus que cette valeur (0,5 à 15 dB, 6 par défaut).
- **Fréquence** : 2 à 16 kHz.
- **Attaque** : en positif, délai avant la réduction (l'attaque passe intacte) ; au-delà de 4 dB demandés,
  l'excédent agit tout de suite (attaque dépendante du programme, façon Maselec MPL-2).
  En négatif, anticipation (latence compensée, jusqu'à 5 ms).
- **Forme** : Shelf ou Cloche. **Stéréo** : Lié (détection sur la moyenne des deux canaux), M/S, Side seul.
- **Delta** : écouter ce qui est retiré.

Release automatique : rapide sur les événements isolés, plus lente sur les passages denses.

## Télécharger

Dernière version vérifiée (liens fixes) : [Tame Windows](https://github.com/V1ancy/Tame/releases/latest/download/Tame-Windows.zip), [Tame Mac](https://github.com/V1ancy/Tame/releases/latest/download/Tame-Mac.zip), [manuel](https://github.com/V1ancy/Tame/releases/latest/download/Tame_Manuel.pdf).

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Tests du moteur : `c++ -O2 -std=c++17 -ISource tests/engine_test.cpp -o engine_test && ./engine_test`

Les builds Windows et macOS sont faits par GitHub Actions à chaque push (onglet Actions, artefacts Tame-Windows et Tame-macOS).
