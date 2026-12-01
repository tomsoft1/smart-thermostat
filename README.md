# Smart Thermostat

Thermostat C++ pour ESP32 / Elecrow / Shelly, avec régulation locale autonome. Le modèle reçu est une **Elecrow DHE03921D 2,1 pouces**, identifié par sa notice et en USB. Le profil `elecrow-21` reprend les broches et les pilotes des exemples officiels du fabricant. Voir [le déploiement sur la carte](docs/deployment-elecrow21.md).

## Écran principal

![Écran principal du thermostat](docs/images/ecran-principal.png)

Capture du simulateur LVGL en 480 × 480, avec données de démonstration.

## Essayer sur ordinateur

```sh
make lvgl
```

Cette commande ouvre l'écran rond LVGL et démarre le portail sur **http://127.0.0.1:8874**. Prérequis : compilateurs C/C++17, CMake ≥ 3.20, pkg-config, SDL2, libcurl et libmosquitto (sur macOS : `brew install cmake pkg-config sdl2 mosquitto`). Un téléchargement des versions fixées de LVGL et ArduinoJson est nécessaire au premier lancement.

- Molette de souris / flèches : modifier la consigne par pas de 0,5 °C.
- Appui / Entrée : réglages, puis **Connexion navigateur** pour afficher l'adresse et le code.
- Ouvrir le portail dans un navigateur et saisir le code de l'écran. Session de dix minutes.
- `+` / `-` : modifier l'ambiance simulée ; `F` : retirer la sonde ; Espace : avancer de 60 s ; Échap : quitter.

La jauge épaisse est graduée de −5 à +40 °C, du bleu au rouge, avec repères tous les 5 °C. Un gros repère indique la consigne, le petit repère cyan la mesure. Les menus affichent les options voisines avec une courte animation de défilement. Le réglage **Wi-Fi sur cet ecran** permet de choisir le réseau à la molette, puis de saisir le mot de passe sur un clavier tactile AZERTY. Le mot de passe est **visible en clair et agrandi**, avec majuscules, chiffres, symboles, effacement, validation et annulation.

Sur macOS, la compilation produit aussi `build/lvgl/Smart Thermostat.app`. `--240` permet d'essayer une résolution de 240 × 240 ; 480 × 480 est le réglage par défaut, sans préjuger du matériel réel.

## Portail de connexion

La même interface web dans `data/web` est utilisée sur ordinateur et prévue pour LittleFS sur ESP32. Elle permet de :

- Rechercher un réseau Wi-Fi, enregistrer ses identifiants et lancer une connexion.
- Configurer l'adresse, le port, le relais et l'authentification du Shelly.
- Tester le Shelly sans commuter ; installer son watchdog ; activer ensuite la régulation.
- Configurer et tester MQTT : serveur, identifiants, TLS, certificat CA et identifiant d'appareil.
- Lire l'état et les logs ; modifier la consigne partagée avec le cadran.

Sur ordinateur, le Wi-Fi est fictif : les réseaux protégés acceptent `thermostat`. Le Shelly est simulé par défaut ; décocher la simulation utilise les véritables RPC HTTP du périphérique configuré. MQTT utilise un broker réel s'il est activé. Les essais automatisés utilisent exclusivement des services locaux isolés.

La session de configuration nécessite un code navigateur temporaire à quatre chiffres (distinct de la clé Wi-Fi), sans exposer les mots de passe dans les réponses API. Les paramètres sont enregistrés dans `.connection.json` (permissions 0600, ignoré par Git), et la consigne dans `.settings`. Ces fichiers locaux ne sont pas chiffrés. L'activation de commande du radiateur est volontairement réarmée après redémarrage ; le watchdog remet Confort en cas de perte du thermostat.

## Partie ESP32

Les modules partagés `src/connection` comprennent la validation, l'API, les sessions et le client Shelly. L'adaptateur ESP32 ajoute AP+STA, portail DNS, WebServer, NVS, MQTT/TLS et deux tâches réseau séparées de LVGL.

```sh
pio run -e esp32-services-check
pio run -e esp32-services-check -t buildfs
```

Ce profil compile les services sur une carte **ESP32-S3 générique de référence**. Il ne doit pas être confondu avec le firmware Elecrow final : il ne comporte ni pilote écran/tactile, ni encodeur ou sonde physique. Aucun matériel n'est flashé par ces commandes. Le portage final et la validation électrique/radio restent à réaliser sur le modèle confirmé.

## Vérification

```sh
make test
cmake -S . -B build/lvgl
cmake --build build/lvgl -j4
ctest --test-dir build/lvgl --output-on-failure
```

Les tests CTest ouvrent des ports en boucle locale et lancent un broker Mosquitto temporaire. Ils ne modifient pas la configuration du simulateur ouvert. Voir [tests](docs/testing.md), [connexion et API](docs/connection.md), [interface LVGL](docs/lvgl.md), [architecture](docs/architecture.md) et [matériel](docs/hardware.md).

Le simulateur console reste disponible via `make && ./build/simulator`. `make screen` lance l'ancienne maquette HTML sur le port 8873 ; le nouveau portail est sur **8874**.

La météo du jour peut être activée dans l’onglet **Météo** du portail : sélection de la ville, puis affichage des conditions et du minimum/maximum avec un pictogramme sous la grande consigne du cadran. Une connexion Internet du thermostat est nécessaire. Voir [configuration et météo](docs/connection.md).
