# Vérification

## Tests du moteur et de la molette

`make test` compile les tests C++17 avec avertissements traités comme erreurs. Le moteur est vérifié sur les seuils stricts, la bande morte, le délai à 59 999/60 000 ms, les bornes et pas de consigne, NaN, humidité invalide, mesure ancienne, péremption, repli Confort, inversion, débordement et persistance de la consigne.

Le parcours Wi-Fi vérifie l'alphabet, la saisie visible, le bouclage, l'effacement, l'annulation, les bornes de longueur, les succès/échecs simulés, un réseau ouvert, une recherche vide et un timeout avec débordement.

## API et intégration

```sh
cmake -S . -B build/lvgl
cmake --build build/lvgl -j4
ctest --test-dir build/lvgl --output-on-failure
```

`connection-core` vérifie les types et valeurs de configuration, la non-divulgation des secrets, la conservation des champs mot de passe vides, les sessions et le verrouillage, les commandes de consigne, les révisions de jobs et les prérequis d'activation Shelly. Un faux transport vérifie qu'un test est en lecture seule, que les commandes sont confirmées et qu'un watchdog arrêté empêche la régulation.

`portal-integration` ouvre des serveurs en boucle locale sur 18876/18877 et un broker Mosquitto temporaire sur 18883. Il utilise une configuration privée dans un répertoire temporaire, sans toucher au simulateur ouvert. Il vérifie les fichiers web servis, l'authentification HTTP, la recherche/connexion Wi-Fi simulée, le challenge digest SHA-256 d'un faux Shelly, la lecture sans commutation, l'installation du watchdog, la protection 0600 du fichier, la publication sur un broker réel et la réception d'une consigne MQTT.

Le faux Shelly exige l'en-tête digest SHA-256, mais ne constitue pas un banc de validation cryptographique du serveur Shelly réel. Les échanges MQTT de ce banc sont en boucle locale sans TLS. Les certificats, identifiants réels et connexions radio devront aussi être testés sur le matériel retenu.

## Compilation embarquée

`pio run -e esp32-services-check` compile les services sur une référence ESP32-S3 générique avec Arduino Core 2.0.17, sans hypothèse de GPIO Elecrow. Le profil ne comporte aucun capteur ni écran physique et ne doit pas être utilisé comme firmware final pour cette carte non confirmée. `-t buildfs` vérifie l'image LittleFS du portail.

## Rendu

Les options `--smoke`, `--240`, `--connection` et `--password` permettent de capturer le véritable rendu LVGL dans `build/lvgl-smoke.bmp`, sans interface graphique ni serveur réseau. Inspecter les rendus 240 et 480 après un changement de disposition. Les essais sur carte, de coupure électrique, de pertes radio et du fil pilote 230 V restent ouverts.
