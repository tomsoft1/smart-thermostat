# LILYGO T-Display S3

Ce profil vise le T-Display S3 standard à écran ST7789, pas les variantes AMOLED. La carte identifiée en USB possède 16 Mo de flash et 8 Mo de PSRAM.

## Programme commun

`src/firmware/ThermostatMain.cpp` contient l’unique `setup()` et `loop()` pour les deux écrans. `include/hardware/FirmwareTarget.h` sélectionne le pilote et la présentation. Régulation, configuration persistante, portail navigateur, météo, MQTT, Shelly et Matter utilisent les mêmes sources.

L’écran rectangulaire affiche la température mesurée, l’humidité, la consigne, l’état de chauffe et la météo. Sans sonde, il indique son absence.

## Commandes

- Bouton GPIO0 : −0,5 °C au relâchement après un appui court (ou éteindre le radiateur en mode manuel si la sonde est absente).
- Bouton GPIO14 : +0,5 °C (ou allumer le radiateur en mode manuel si la sonde est absente).
- Appui de 700 ms sur un bouton : ouvrir la connexion navigateur ; sur l’écran du code, un appui court sur l’un des boutons revient à l’accueil sans modifier la consigne. Un appui long permet aussi de revenir.
- Après atténuation ou extinction, le premier appui réveille seulement l’écran.

Le portail conserve le code à quatre chiffres et la configuration habituelle. Le Wi-Fi peut donc être configuré sans clavier physique.

## Sonde

SHT31 externe : alimentation compatible 3,3 V, masse commune, SDA GPIO18 et SCL GPIO17. Les broches I²C de l’Elecrow ne s’appliquent pas à cette carte.

## Compilation

```sh
pio run -e tdisplay-s3-matter
pio run -e tdisplay-s3-matter -t buildfs
```

Le profil `tdisplay-s3` permet aussi une compilation sans Matter. La variante Matter reprend la table de partitions 16 Mo et les limites d’attestation décrites dans [Matter](matter.md). Pour une première installation, charger bootloader, table de partitions, application et LittleFS ; ne pas se contenter de l’application d’un autre projet. Ne pas effacer toute la flash pour une mise à jour ordinaire.

```sh
pio run -e tdisplay-s3-matter -t upload
pio run -e tdisplay-s3-matter -t uploadfs
python scripts/check_device.py --board tdisplay-s3 --port /dev/cu.usbmodem1101 --reset --duration 55 --output build/tdisplay-s3/device-boot.log
```

Adapter le port USB à la machine. Une sonde et des réglages réseau/Shelly valides sont nécessaires pour tester la régulation réelle. L’appairage Alexa reste à vérifier avec un contrôleur Matter.
