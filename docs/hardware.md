# Validation matérielle — ouverte

La notice reçue le 1er décembre 2026 confirme une Elecrow **DHE03921D**, 2,1 pouces. La liaison USB a confirmé ESP32-S3 révision 0.2 et 16 Mo de flash. Le profil matériel `elecrow-21` et les broches de ses pilotes sont maintenant fondés sur le commit fabricant `ab19dc1ac4f3ebadc72ac42a9c80797d6870720e`.

Voir [déploiement DHE03921D](deployment-elecrow21.md) pour les sources, le brochage, les versions et la procédure. Les notes ci-dessous décrivent la phase de recherche initiale.

## Ressources consultées le 29 novembre 2026

Les deux liens initiaux du cahier des charges ont retourné HTTP 403 dans l'outil de consultation. Les pages officielles indexées suivantes et le dépôt fabricant ont pu être retrouvés :

- [Cours Elecrow 1,28 pouce](https://www.elecrow.com/wiki/1.28_inch_Rotary_Display_Arduino_Course_Index.html).
- [Exemple Arduino/LVGL officiel](https://www.elecrow.com/wiki/1.28_Arduino_LVGL_Rotary_Guide.html).
- [Dépôt fabricant 1,28 pouce](https://github.com/Elecrow-RD/CrowPanel-1.28inch-HMI-ESP32-Rotary-Display-240-240-IPS-Round-Touch-Knob-Screen).
- [PlatformIO natif](https://docs.platformio.org/en/latest/platforms/native.html).
- [Shelly RPC Gen2+](https://shelly-api-docs.shelly.cloud/gen2/) : intégration reportée à la phase 3.

Le cours 1,28 pouce décrit un affichage 240 × 240 et un exemple avec Arduino Core 3.3.8, LVGL 9.1.0 et LovyanGFX 1.2.26. Ces indications concernent cet exemple et ne valident pas notre matériel. Ne pas les transposer à un 2,1 pouces. Les fichiers de pilotes, de configuration et d'UI fournis avec l'exemple doivent être conservés ensemble. Aucune de ces bibliothèques n'est requise par le simulateur.

## Avant le premier firmware

- [ ] Confirmer référence, diagonale, révision et marquage PCB.
- [ ] Récupérer le dépôt correspondant et figer un commit fabricant.
- [ ] Vérifier schéma, contrôleurs, GPIO LCD/tactile/encodeur, PSRAM, flash et alimentation.
- [ ] Identifier bus et broches I²C disponibles, adresses et résistances de tirage pour SHT31.
- [ ] Compiler l'exemple fabricant intact et tester affichage, tactile et molette.
- [ ] Ajouter un environnement PlatformIO Arduino avec versions exactes compatibles.
- [ ] Implémenter Display/LVGL, RotaryEncoder, Sensor/SHT31 et Settings/Preferences.
- [ ] Tester acquisition toutes les 5 s et restauration NVS après coupure.

Le Shelly et le fil pilote ne sont pas raccordés pour ce MVP. La séparation basse tension/230 V et la validation électrique restent des prérequis au montage définitif. Le thermostat interne du radiateur demeure la limitation locale de température.
