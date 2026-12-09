# Smart Thermostat

Thermostat C++ pour ESP32 / Elecrow / Shelly, avec régulation locale autonome. Le modèle reçu est une **Elecrow DHE03921D 2,1 pouces**, identifié par sa notice et en USB. Le profil `elecrow-21` reprend les broches et les pilotes des exemples officiels du fabricant. Voir [le déploiement sur la carte](docs/deployment-elecrow21.md).

## Branche expérimentale Matter

Ce worktree ajoute un thermostat **Matter Wi-Fi**, avec consigne, température et modes Heat/Off, ainsi qu’un onglet d’appairage avec QR local. Compiler avec `pio run -e elecrow-21-matter`. Cette version est en cours de validation matérielle et utilise une attestation de développement. Lire [la procédure Matter et ses limites](docs/matter.md) avant de flasher : sa table de partitions ajoute une NVS dédiée, avec import de la configuration stable.

## Matériel utilisé

Une seconde cible **LILYGO T-Display S3** (ST7789, 320 × 170 en paysage) partage le même programme principal et les mêmes services ; seuls le pilote matériel et l’interface changent. Ses deux boutons règlent la consigne de −/+ 0,5 °C ; un appui long ouvre ou ferme la connexion navigateur. Voir [le guide T-Display S3](docs/deployment-tdisplay-s3.md).

| Élément | Modèle et rôle |
|---|---|
| Écran et contrôleur | **Elecrow CrowPanel Rotary 2,1″ — DHE03921D**, ESP32-S3, écran IPS rond tactile **480 × 480**, molette rotative avec bouton |
| Mémoire de la carte testée | **16 Mo de flash** et **8 Mo de PSRAM** |
| Sonde d’ambiance | **SHT31 externe**, température et humidité sur le connecteur I²C de l’écran |
| Actionneur | **Shelly 1 Gen3**, commandé sur le réseau par l’API HTTP RPC Shelly |
| Alimentation de l’écran | **USB 5 V**, également utilisé pour programmer la carte |

Le modèle **2,1″** utilise le pilote LCD ST7701 et le tactile CST8XX. Le profil de compilation est `elecrow-21` ; les pilotes de l’écran 1,28″ ne sont pas interchangeables avec ce modèle.

Pour remplacer le câble USB à petite fiche, voir [le connecteur et le brochage USB](docs/usb-cable-elecrow21.md).

### Branchement de la sonde

Utiliser le connecteur externe **I²C** et suivre les repères des broches, sans se fier aux couleurs des fils :

| Écran / connecteur I²C | Sonde SHT31 |
|---|---|
| 3V3 | VCC / VIN compatible 3,3 V |
| GND | GND |
| SDA — GPIO38 | SDA |
| SCL — GPIO39 | SCL |

Le firmware recherche la sonde aux adresses **0x44** et **0x45**, puis relève température et humidité toutes les **5 secondes**. Sans sonde disponible, l’écran affiche son absence et ne remplace pas les mesures par des valeurs fictives.

Le Shelly communique par Wi-Fi : aucune liaison GPIO n’est nécessaire entre lui et l’ESP32. Son alimentation et son câblage côté chauffage doivent suivre la notice du modèle et être réalisés par une personne qualifiée ; le secteur ne doit jamais être raccordé aux connecteurs basse tension de l’écran.

Pour le montage mural, une platine adaptatrice peut utiliser les fixations **M3 arrière**, en laissant libres la molette, le passage USB et la ventilation. Vérifier les entraxes et la profondeur des vis avant fabrication ; placer la sonde à l’écart de la chaleur dégagée par l’écran.

Voir le [brochage et le déploiement](docs/deployment-elecrow21.md), les [notes matérielles](docs/hardware.md) et les [exemples officiels Elecrow 2,1″](https://github.com/Elecrow-RD/CrowPanel-2.1inch-HMI-ESP32-Rotary-Display-480-480-IPS-Round-Touch-Knob-Screen).

## Écran principal

![Écran principal du thermostat](docs/images/ecran-principal.png)

Capture du simulateur LVGL en 480 × 480, avec données de démonstration.

## Essayer sur ordinateur

```sh
make lvgl
```

Cette commande ouvre l'écran rond LVGL et démarre le portail sur **http://127.0.0.1:8874**. Prérequis : compilateurs C/C++17, CMake ≥ 3.20, pkg-config, SDL2, libcurl et libmosquitto (sur macOS : `brew install cmake pkg-config sdl2 mosquitto`). Un téléchargement des versions fixées de LVGL et ArduinoJson est nécessaire au premier lancement.

- Molette de souris / flèches : modifier la consigne par pas de 0,5 °C.
- Appui / Entrée : ouvrir directement **Connexion navigateur** pour afficher l’adresse et le code ; un nouvel appui revient au cadran.
- Ouvrir le portail dans un navigateur et saisir le code de l'écran. Session de dix minutes.
- `+` / `-` : modifier l'ambiance simulée ; `F` : retirer la sonde ; Espace : avancer de 60 s ; Échap : quitter.

La jauge épaisse est graduée de −5 à +40 °C, du bleu au rouge, avec repères tous les 5 °C. Un gros repère indique la consigne, le petit repère cyan la mesure.

Sur macOS, la compilation produit aussi `build/lvgl/Smart Thermostat.app`. `--240` permet d'essayer une résolution de 240 × 240 ; 480 × 480 est le réglage utilisé par la carte Elecrow 2,1″.

## Portail de connexion

La même interface web dans `data/web` est utilisée sur ordinateur et servie depuis LittleFS sur ESP32. Elle permet de :

- Rechercher un réseau Wi-Fi, enregistrer ses identifiants et lancer une connexion.
- Configurer l'adresse, le port, le relais et l'authentification du Shelly.
- Tester le Shelly sans commuter ; installer son watchdog ; activer ensuite la régulation.
- Configurer et tester MQTT : serveur, identifiants, TLS, certificat CA, identifiant d’appareil et préfixe de topics.
- Lire l'état et les logs ; modifier la consigne partagée avec le cadran.

Sur ordinateur, le Wi-Fi est fictif : les réseaux protégés acceptent `thermostat`. Le Shelly est simulé par défaut ; décocher la simulation utilise les véritables RPC HTTP du périphérique configuré. MQTT utilise un broker réel s'il est activé. Les essais automatisés utilisent exclusivement des services locaux isolés.

La session de configuration nécessite un code navigateur temporaire à quatre chiffres (le point d’accès du thermostat est ouvert, sans mot de passe), sans exposer les mots de passe dans les réponses API. Sur ordinateur, les paramètres sont enregistrés dans `.connection.json` (permissions 0600, ignoré par Git), et la consigne dans `.settings`. Ces fichiers locaux ne sont pas chiffrés. L'activation de commande du radiateur est volontairement réarmée après redémarrage ; le watchdog remet Confort en cas de perte du thermostat.

## Partie ESP32

Les modules partagés `src/connection` comprennent la validation, l'API, les sessions et le client Shelly. L'adaptateur ESP32 ajoute AP+STA, portail DNS, WebServer, NVS, MQTT/TLS et deux tâches réseau séparées de LVGL.

Le firmware de l’écran se compile avec **PlatformIO Core ≥ 6.1.19** :

```sh
pio run -e elecrow-21
pio run -e elecrow-21 -t buildfs
```

Le firmware et LittleFS doivent tous deux être téléversés lors de la première installation. Les paramètres sont enregistrés en **NVS**, conservés après redémarrage, avec vérification de sauvegarde et reconnexion Wi-Fi automatique. Depuis le cadran, appuyer sur la molette pour ouvrir le portail ; sur le même réseau, l’adresse locale par défaut est **http://thermostat.local**.

Voir la [procédure complète de déploiement](docs/deployment-elecrow21.md). Le profil générique `esp32-services-check` est un banc de compilation des services, pas le firmware de cet écran.

## MQTT et OpenSensor Cloud

Le thermostat peut envoyer ses mesures à **[OpenSensor Cloud](https://opensensorcloud.com/)** ou à un autre broker MQTT. La configuration se fait dans l’onglet **Serveur** du portail : hôte, port, utilisateur, mot de passe, TLS et préfixe des topics.

Pour le point d’accès OpenSensor Cloud testé avec ce projet :

- Broker : `mqtt.opensensorcloud.com`, port **1884**, TLS désactivé sur ce point d’accès (connexion non chiffrée).
- Préfixe : `osc/test/<identifiant du compte>`, **sans `/telemetry` final**.
- Topic construit automatiquement : `osc/test/<identifiant du compte>/telemetry`.
- Contenu périodique : température, humidité, consigne, demande de chauffage, état réel du relais et météo actuelle disponible (`temperature`, `condition`).
- Les changements de disponibilité de la sonde et d’état du Shelly sont envoyés comme événements ponctuels sur ce même topic ; les min/max restent affichés uniquement à l’écran.

Utiliser les identifiants fournis par votre propre compte, jamais des identifiants d’exemple. Ce profil OpenSensor Cloud publie la télémétrie sans abonnement de commande. Pour les autres brokers, les topics et commandes de consigne sont décrits dans la [documentation de connexion et MQTT](docs/connection.md).

## Vérification

```sh
make test
cmake -S . -B build/lvgl
cmake --build build/lvgl -j4
ctest --test-dir build/lvgl --output-on-failure
```

Les tests CTest ouvrent des ports en boucle locale et lancent un broker Mosquitto temporaire. Ils ne modifient pas la configuration du simulateur ouvert. Voir [tests](docs/testing.md), [connexion et API](docs/connection.md), [interface LVGL](docs/lvgl.md), [architecture](docs/architecture.md) et [matériel](docs/hardware.md).

Le simulateur console reste disponible via `make && ./build/simulator`. `make screen` lance l'ancienne maquette HTML sur le port 8873 ; le nouveau portail est sur **8874**.

La météo peut être activée dans l’onglet **Météo** du portail : sélection de la ville, puis affichage de la météo actuelle, de la température extérieure et du minimum/maximum du jour avec un pictogramme sous la grande consigne du cadran. La récupération est effectuée toutes les dix minutes. Une connexion Internet du thermostat est nécessaire. Voir [configuration et météo](docs/connection.md).

## Support mural imprimable

Un [support paramétrique fixé aux trois M3 arrière](hardware/enclosure/wall-mount/README.md) fournit les STL, les solides STEP, un gabarit d’essai et les sources. Les entraxes proviennent du STEP officiel Elecrow. **Vérifier le gabarit, les vis et le dégagement des câbles sur le matériel réel avant montage définitif.**

Les [commandes MQTT](docs/mqtt-commands.md) règlent la consigne et les modes Auto/Éco/Confort, sur un broker classique ou via les commandes génériques OpenSensor Cloud.
