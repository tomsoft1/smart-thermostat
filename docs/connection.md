# Connexion par navigateur

## Parcours utilisateur

Sur l'écran rond : appuyer → Connexion navigateur. Sur ordinateur, ouvrir http://127.0.0.1:8874 et recopier le code affiché. Sur ESP32, se connecter au Wi-Fi `Thermostat-XXXXXX` avec ce même code puis ouvrir http://192.168.4.1. Le point d'accès fonctionne en AP+STA : la tentative de connexion au réseau domestique laisse le portail disponible. Le DNS captive portal facilite l'accès, mais une ouverture automatique par le téléphone n'est pas garantie ; l'adresse IP reste affichée.

Le mode expire après dix minutes, ou se ferme depuis l'écran/le navigateur. Le code et la session sont renouvelés à la prochaine ouverture. Le serveur sur le réseau local reste présent mais les API de commande sont verrouillées hors de ce mode. Le thermostat continue sa régulation dans tous les menus, y compris pendant les opérations réseau.

## Wi-Fi

Recherche asynchrone côté radio, limitée à vingt SSID visibles, sans doublons. Connexion avec délai maximal de vingt secondes dans la tâche réseau. Le formulaire accepte aussi un SSID saisi manuellement. Les phrases de passe WPA personnelles de 8 à 63 caractères et les réseaux ouverts sont pris en charge ; pas de WPA Enterprise ni de clé hexadécimale de 64 caractères.

La configuration à la molette et le portail partagent ConnectionManager via ConnectionWifiService. Le mot de passe saisi sur l'écran est lisible en clair et les treize caractères voisins forment la roue de sélection. Dans le navigateur, les champs restent de type mot de passe. Les réponses API n'exposent jamais les secrets enregistrés. Un champ mot de passe vide conserve le précédent ; `clear_password: true` l'efface, sous réserve de validation.

Sur ordinateur, seuls des réseaux fictifs sont listés, sans modifier le Wi-Fi du Mac. `thermostat` est le mot de passe de démonstration. Sur ESP32, les identifiants sont stockés en blob NVS et le réseau enregistré est rejoint au démarrage. Le chiffrement de NVS/flash dépendra du profil de déploiement matériel ; il n'est pas activé par le profil générique de vérification.

## Shelly

Configurer IP ou nom d'hôte (sans schéma ni chemin), port HTTP, index du relais, mot de passe de l'utilisateur `admin` et inversion. Les appels passent par le thermostat, ce qui évite les contraintes CORS du navigateur.

Le test utilise `Shelly.GetDeviceInfo` puis `Switch.GetStatus` : il ne change pas le relais. Les RPC réels utilisent des délais de connexion/lecture, la vérification de réponse et l'authentification digest SHA-256 lorsqu'elle est activée. L'adaptateur PC utilise libcurl, celui de l'ESP32 calcule la réponse au challenge HTTP.

Le bouton watchdog crée ou met à jour uniquement le script nommé `Smart Thermostat watchdog`, l'active au démarrage et le lance. Le code est généré pour le relais et l'inversion choisis. L'activation de régulation exige une communication fonctionnelle et la vérification du code complet du script et de son état en cours d'exécution.

Pendant la régulation, le thermostat envoie un heartbeat par `Script.Eval` toutes les cinq secondes, maintenu uniquement en RAM sur le Shelly. Aucune écriture KVS/flash n'est effectuée à chaque heartbeat. Après 45 secondes sans heartbeat, le Shelly revient à Confort. Pour l'inversion par défaut : Confort = relais OFF. Une modification du relais/adresse/inversion désarme la commande et impose une nouvelle vérification. Au redémarrage du thermostat, la commande réelle doit être réarmée dans le portail.

Chaque commande `Switch.Set` est suivie d'une lecture confirmant l'état réel. En cas d'erreur, l'état devient inconnu, les heartbeats cessent, puis le watchdog assure le repli. La désactivation tente un retour immédiat à Confort. Le mode simulation ne contacte aucun appareil physique.

Le script de référence `scripts/shelly-watchdog.js` correspond au relais 0, inversion par défaut. L'installation depuis le portail adapte automatiquement ces valeurs.

## Serveur MQTT et notifications

MQTT est facultatif. Configurer serveur, port, utilisateur, mot de passe, identifiant de thermostat et, avec TLS, certificat CA PEM. La vérification du certificat reste activée. Sur ESP32, TLS attend aussi une heure correcte, synchronisée par NTP. Tous les clients réseau résident dans la tâche réseau ; LVGL n'attend pas le broker.

Topics préfixés par `thermostat/{device_id}/` :

| Topic | Direction | Retained |
|---|---|---|
| temperature, humidity | thermostat → serveur | oui |
| setpoint/state | thermostat → serveur | oui |
| setpoint/set | serveur → thermostat | non |
| heating/state, relay/state | thermostat → serveur | oui |
| shelly/availability | thermostat → serveur | oui |
| availability | thermostat → serveur, LWT offline | oui |
| status | thermostat → serveur, JSON | oui |
| events | thermostat → serveur, changements de disponibilité sonde/Shelly | non |

Les publications ont une période de cinq secondes. Les consignes entrantes sont validées : nombre fini, plage 7–28 °C et pas 0,5 °C. Les commandes invalides sont ignorées. Les états sont publiés en QoS 1 sur le PC et QoS 0 sur ESP32 (limite de publication de PubSubClient 2.8) ; la souscription aux commandes utilise QoS 1. Le serveur peut s'abonner aux événements et disponibilités pour envoyer ses notifications. Aucun service tiers de notification n'est créé ou contacté automatiquement.

## API

Toutes les réponses sont JSON. Les opérations lentes renvoient 202 et sont traitées dans une file hors de la tâche HTTP/LVGL. Une nouvelle révision de configuration invalide les opérations en attente utilisant d'anciens paramètres.

| Méthode | Route | Usage |
|---|---|---|
| GET | /api/public | nom, simulation, mode connexion (sans secret) |
| POST | /api/login | `{ "code": "..." }` → token temporaire |
| GET, PUT | /api/config | lecture expurgée / modification partielle validée |
| GET | /api/status | mesure, consigne, état des connexions |
| POST | /api/wifi/scan | lancer une recherche |
| GET | /api/wifi/networks | résultats de recherche |
| POST | /api/wifi/connect | connexion avec les paramètres enregistrés |
| POST | /api/shelly/test | lire les informations et le relais |
| POST | /api/shelly/watchdog | installer/mettre à jour le script de secours |
| POST | /api/mqtt/test | vérifier l'accès au broker configuré |
| PUT | /api/setpoint | `{ "setpoint": 19.5 }` |
| GET | /api/logs | journal borné, sans mots de passe ni corps des requêtes |
| POST | /api/connection/close | fermer le mode Connexion |

Après login : `Authorization: Bearer <token>` pour toutes les routes sauf public/login. Le token reste en mémoire dans le navigateur ; il n'est pas conservé dans localStorage. Limite des corps : 12 000 octets. Codes d'erreur : 400 JSON incorrect, 401 accès refusé, 409 prérequis Shelly manquant, 413 corps trop grand, 422 paramètres invalides, 423 mode fermé et 429 file pleine ou trop de tentatives d'authentification.

Le portail HTTP est destiné au réseau local et au point d'accès protégé de configuration. Le déploiement Internet direct n'est pas prévu. Les identifiants ne sont pas renvoyés dans les réponses ni dans les logs ; sur PC, `.connection.json` est privé (0600) mais non chiffré.

## Intégration ESP32

Le profil `esp32-services-check` fixe PlatformIO espressif32 6.10.0 / Arduino Core 2.0.17, ArduinoJson 7.3.1 et PubSubClient 2.8. Il sert uniquement à vérifier la compilation des services sur ESP32-S3 générique, sans pilotes Elecrow ni acquisition physique. Les fichiers web sont compilables en image LittleFS par `pio run -e esp32-services-check -t buildfs`.

Le futur firmware doit créer les objets suivants après initialisation Arduino (dans setup), puis les conserver pendant toute la durée de l’application :

```cpp
ConnectionManager connections(EspConnectionRuntime::loadConfig(), false,
    "http://192.168.4.1", EspConnectionRuntime::apName());
EspConnectionRuntime services(connections);
ConnectionWifiService wifiService(connections, false);
WifiSetup wifiSetup(wifiService, &connections);
ThermostatScreen screen;
// Après initialisation réelle des pilotes, LVGL et LittleFS :
services.start();
screen.create(lv_screen_active(), actualDisplayDiameter, wifiSetup);
```

Dans la boucle UI : transmettre les crans à `screen.rotate()`, les appuis à `screen.press()`, lire `connections.takeSetpoint()`, réguler localement, publier l'état par `connections.publishState(controller.state())`, puis appeler `wifiSetup.tick(millis())`, `screen.render()` et `lv_timer_handler()`. Les deux tâches de service assurent HTTP/DNS et les entrées/sorties réseau. Les buffers et budgets de RAM de l'écran doivent être adaptés au matériel confirmé.

## Références officielles

- https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html
- https://shelly-api-docs.shelly.cloud/gen2/General/Authentication/
- https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/
- https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Script/
- https://github.com/knolleary/pubsubclient
