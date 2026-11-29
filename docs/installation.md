# Installation

Depuis le répertoire smart-thermostat, lancer `make test`, puis `make` et `./build/simulator`. Aucun paquet Python ou service n'est requis. Le programme ne fait aucun accès réseau.

PlatformIO : installer PlatformIO Core selon sa documentation officielle puis `pio run -e native` pour compiler, ou `pio run -e native -t exec` pour exécuter. Le compilateur natif doit être présent dans PATH. La configuration ne comprend volontairement pas de cible ESP32 tant que le modèle n'est pas confirmé.

Exemple : saisir `t 18.6 52` (demande active, relais OFF), `w 60`, puis `t 19.4 52` (demande inactive, relais ON). L'avance de 60 s fait brièvement passer la sonde en défaut avant l'injection suivante, car son délai de validité est de 15 s. Pour simuler une régulation continue, injecter des mesures espacées de 5 s.

La persistance ne stocke aucun secret. Supprimer `.settings` rétablit la consigne de 19 °C. Les tests utilisent un fichier distinct `.settings-test`, supprimé après exécution.
