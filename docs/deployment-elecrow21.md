# Déploiement Elecrow DHE03921D

## Matériel identifié le 1er décembre 2026

La notice photographiée confirme `2.1 Inch IPS Rotary HMI Display`, SKU `DHE03921D`. L'identification USB/ROM a confirmé un ESP32-S3 révision 0.2 et 16 Mo de flash ; le premier démarrage du firmware a confirmé 8 Mo de PSRAM. Le firmware utilise le brochage du fichier fabricant `Board21.h` et l'initialisation ST7701 de son exemple Arduino, au commit `ab19dc1ac4f3ebadc72ac42a9c80797d6870720e`.

Source : https://github.com/Elecrow-RD/CrowPanel-2.1inch-HMI-ESP32-Rotary-Display-480-480-IPS-Round-Touch-Knob-Screen/blob/ab19dc1ac4f3ebadc72ac42a9c80797d6870720e/example/Arduino/Examples/Lesson02-Rotate/Board21.h

| Fonction | Référence fabricant |
|---|---|
| LCD | ST7701 RGB, 480 × 480, séquence `st7701_type5_init_operations` |
| I²C | SDA GPIO38, SCL GPIO39 |
| Tactile CST8XX | adresse 0x15 |
| Expandeur PCF8574 | adresse 0x21 ; bouton de molette sur P5 |
| Encodeur A / B | GPIO42 / GPIO4 |
| Rétroéclairage | GPIO6 |
| PSRAM | 8 Mo détectés, mode OPI indiqué par l'exemple fabricant |

Le profil `elecrow-21` fixe le Core Arduino 3.3.8 via pioarduino 55.03.38-1, LVGL 9.1.0, Arduino GFX 1.6.7, CST8XX 1.1.1, PCF8574 2.3.7, BusIO 1.16.2 et SHT31 2.2.2. PlatformIO Core 6.1.19 est nécessaire pour cette version du port.

## Construire

Depuis la racine smart-thermostat, l'environnement local utilisé pour ce déploiement est :

```sh
export PLATFORMIO_CORE_DIR="$PWD/build/pio-core"
PIO="$PWD/build/elecrow21/venv/bin/pio"
"$PIO" run -e elecrow-21
"$PIO" run -e elecrow-21 -t buildfs
```

Sur une autre machine, installer PlatformIO Core ≥ 6.1.19 et utiliser `pio` à la place du chemin local. Les dépendances sont téléchargées lors du premier build. Les artefacts sont dans `.pio/build/elecrow-21/`.

La table de partitions est celle fournie avec le dépôt fabricant : application à 0x10000, image LittleFS à 0xA10000, NVS à 0x9000. Ce premier port conserve ce découpage et ne propose pas encore d'OTA.

## Sauvegarde et transfert

La sauvegarde d'origine est locale et privée : `build/backups/dhe03921d-factory-20261201.bin`, avec empreinte et état de vérification dans le fichier JSON adjacent. Le script `scripts/backup_flash.py` lit la flash sans l'écrire. Il reconstruit les blocs vierges uniquement après comparaison avec leur empreinte calculée sur la carte, puis vérifie l'empreinte de toute la sauvegarde. Il peut reprendre une lecture interrompue sur la même puce.

```sh
"$PIO" run -e elecrow-21 -t upload --upload-port /dev/cu.usbmodem13101
"$PIO" run -e elecrow-21 -t uploadfs --upload-port /dev/cu.usbmodem13101
"$PIO" device monitor --port /dev/cu.usbmodem13101 --baud 115200
```

Le nom du port peut changer : vérifier avec `pio device list`. Le profil force `usb-reset`, nécessaire pour réentrer de façon fiable dans le chargeur USB/JTAG après le démarrage du firmware. Le firmware et l'image LittleFS doivent tous deux être transférés. Le port `esp32-services-check` reste un simple banc de compilation ; ce n'est pas le profil à flasher sur cet écran.

## Premier démarrage

Le firmware annonce sur USB la PSRAM, l'initialisation LCD/tactile, le démarrage des services, la présence de SHT31 et un état de santé toutes les dix secondes. Sans SHT31 branchée, il affiche « Sonde indisponible » et ne produit pas de mesure simulée. La régulation demande alors le repli Confort si un Shelly a ensuite été associé et explicitement activé.

Tourner règle la consigne ; appuyer ouvre les réglages. Choisir Connexion navigateur affiche le nom du point d'accès, l'adresse http://192.168.4.1 et le code temporaire. Sur un téléphone, rejoindre ce Wi-Fi sans mot de passe, puis ouvrir l'adresse et saisir le code navigateur à quatre chiffres dans le portail. Le bouton physique est validé au relâchement après anti-rebond ; tourner pendant l'appui annule la validation.

Le stockage de consigne est Preferences/NVS, avec sauvegarde différée d'une seconde. Les transactions réseau restent sur les tâches de service. Tous les appels LVGL, le tactile, le bouton I²C et la sonde sont exécutés sur la boucle graphique ; le second échantillonnage de l'encodeur ne lit que ses GPIO et transmet un compteur atomique.

## Limites de validation

Un log d'initialisation réussi ne remplace pas l'observation de la dalle. Le rendu, le sens et le nombre de crans de molette, l'appui et le tactile doivent être confirmés sur l'appareil. La sonde externe et la commande d'un radiateur réel nécessitent leurs essais propres. L'échec MQTT connu du simulateur PC demeure décrit dans docs/status.md ; l'adaptateur ESP32 utilise PubSubClient et doit être vérifié avec le réseau et le broker configurés sur la carte.

## Diagnostic de la sonde

La version 0.4.2 énumère au démarrage les adresses I²C qui répondent sur SDA38/SCL39 (`[i2c]`). Ce balayage n’a lieu qu’au démarrage pour ne pas ralentir la saisie tactile. Les adresses de sonde essayées sont 0x44 puis 0x45. Les lignes `[sensor]` distinguent l’initialisation réussie, les valeurs lues et un échec de mesure I²C/CRC. Le firmware retente la détection toutes les cinq secondes ; aucune température de remplacement n’est affichée en cas d’absence.
