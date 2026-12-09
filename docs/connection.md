# Connexion par navigateur

## Parcours utilisateur

Sur l'écran rond : appuyer : ouverture directe de Connexion navigateur. Sur ordinateur, ouvrir http://127.0.0.1:8874 et recopier le code affiché. Sur ESP32, se connecter au Wi-Fi `Thermostat-XXXXXX` **sans mot de passe**, puis ouvrir http://192.168.4.1. Le point d'accès fonctionne en AP+STA : la tentative de connexion au réseau domestique laisse le portail disponible. Le DNS captive portal facilite l'accès, mais une ouverture automatique par le téléphone n'est pas garantie ; l'adresse IP reste affichée.

Le code du navigateur comporte exactement **quatre chiffres**, y compris les zéros initiaux. Le point d’accès de configuration est ouvert, sans clé Wi-Fi ; le code affiché est demandé uniquement dans le navigateur. Les cinq tentatives et le délai anti-bruteforce restent appliqués.

Le mode expire après dix minutes, ou se ferme depuis l'écran/le navigateur. Le code et la session sont renouvelés à la prochaine ouverture. Le serveur sur le réseau local reste présent mais les API de commande sont verrouillées hors de ce mode. Le thermostat continue sa régulation dans tous les menus, y compris pendant les opérations réseau.

## Wi-Fi

Recherche asynchrone côté radio, limitée à vingt SSID visibles, sans doublons. Connexion avec délai maximal de vingt secondes dans la tâche réseau. Le formulaire accepte aussi un SSID saisi manuellement. Les phrases de passe WPA personnelles de 8 à 63 caractères et les réseaux ouverts sont pris en charge ; pas de WPA Enterprise ni de clé hexadécimale de 64 caractères.

La configuration sur l’écran et le portail partagent ConnectionManager via ConnectionWifiService. Le réseau est choisi à la molette ; le mot de passe est saisi sur un clavier tactile AZERTY et affiché en clair dans un champ agrandi. Dans le navigateur, les mots de passe Wi-Fi, Shelly et MQTT sont visibles en clair pendant la saisie, avec correction orthographique et capitalisation automatiques désactivées. Les réponses API n'exposent jamais les secrets enregistrés. Un champ mot de passe vide conserve le précédent ; `clear_password: true` l'efface, sous réserve de validation.

Sur ordinateur, seuls des réseaux fictifs sont listés, sans modifier le Wi-Fi du Mac. `thermostat` est le mot de passe de démonstration. Sur ESP32, les identifiants sont stockés en blob NVS et le réseau enregistré est rejoint au démarrage. Le chiffrement de NVS/flash dépendra du profil de déploiement matériel ; il n'est pas activé par le profil générique de vérification.

## Shelly

Configurer IP ou nom d'hôte (sans schéma ni chemin), port HTTP, index du relais, mot de passe de l'utilisateur `admin` et inversion. Les appels passent par le thermostat, ce qui évite les contraintes CORS du navigateur.

Le test utilise `Shelly.GetDeviceInfo` puis `Switch.GetStatus` : il ne change pas le relais. Les RPC réels utilisent des délais de connexion/lecture, la vérification de réponse et l'authentification digest SHA-256 lorsqu'elle est activée. L'adaptateur PC utilise libcurl, celui de l'ESP32 calcule la réponse au challenge HTTP.

Le bouton watchdog crée ou met à jour uniquement le script nommé `Smart Thermostat watchdog`, l'active au démarrage et le lance. Le code est généré pour le relais et l'inversion choisis. Le watchdog est facultatif. L’activation de régulation exige uniquement un test réussi et un relais joignable. S’il est installé et actif, son heartbeat est conservé ; son absence ou son arrêt ne bloque plus les commandes. Sans watchdog, une perte de liaison laisse le relais dans son dernier état.

Pendant la régulation, le thermostat envoie un heartbeat par `Script.Eval` toutes les cinq secondes, maintenu uniquement en RAM sur le Shelly. Aucune écriture KVS/flash n'est effectuée à chaque heartbeat. Après 45 secondes sans heartbeat, le Shelly revient à Confort. Pour l'inversion par défaut : Confort = relais OFF. Une modification du relais/adresse/inversion désarme la commande et impose une nouvelle vérification. Une fois le Shelly activé, l'activation est conservée en mémoire au redémarrage tout en revérifiant le relais (et le watchdog s'il est installé) avant chaque commande.

Chaque commande `Switch.Set` est suivie d'une lecture confirmant l'état réel. En cas d'erreur, l'état devient inconnu, les heartbeats cessent, puis le watchdog assure le repli s’il est installé et actif. La désactivation tente un retour immédiat à Confort. Le mode simulation ne contacte aucun appareil physique.

Le script de référence `scripts/shelly-watchdog.js` correspond au relais 0, inversion par défaut. L'installation depuis le portail adapte automatiquement ces valeurs.

## Serveur MQTT et notifications

MQTT est facultatif. Configurer serveur, port, utilisateur, mot de passe, identifiant de thermostat, préfixe des topics et, avec TLS, certificat CA PEM. Le préfixe vide conserve `thermostat/<identifiant>` ; `maison/salon` remplace cette base pour les publications et commandes. Les `/` finaux sont retirés ; `+`, `#` et caractères de contrôle sont refusés. La vérification du certificat reste activée. Sur ESP32, TLS attend aussi une heure correcte, synchronisée par NTP. Tous les clients réseau résident dans la tâche réseau ; LVGL n'attend pas le broker.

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
| PUT | /api/heating | `{ "enabled": true }` |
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

## Portail par onglets (0.5.0)

Le portail utilise un fond blanc, des actions bleues et noires, et quatre onglets : Wi-Fi, Radiateur, Serveur, Activité. Un seul panneau est visible ; les champs restent conservés quand on change d’onglet. Les onglets se parcourent aussi aux flèches du clavier. Température, humidité et consigne restent visibles dans le résumé.

La recherche expose séparément son état (`idle`, `pending`, `ready`, `error`), son détail et sa génération dans `/api/wifi/networks`. Une recherche échouée ou annulée efface les anciens résultats. Une connexion STA déjà établie n’écrase plus ce diagnostic. Un second scan est refusé tant que le premier est en cours. Le portail indique la progression, les résultats vides et les erreurs, limite ses requêtes à six secondes et conserve la session lors d’une coupure radio transitoire.

Sur ESP32, la reconnexion automatique est suspendue pendant le scan, une tentative STA non aboutie est arrêtée, puis la politique de reconnexion est restaurée. Le point d’accès reste actif. Le scan actif utilise des séjours de 30–120 ms par canal pour limiter l’interruption du lien avec le téléphone. Les journaux USB `[wifi]` indiquent le résultat, le nombre de réseaux, le délai et l’état du point d’accès, sans publier les noms de réseaux ni les mots de passe. Le test de maintien de connexion sur le matériel reste à effectuer après rebranchement de l’écran.

Un aperçu isolé du portail peut être lancé avec `./build/lvgl/portal-tests --preview` : adresse et code temporaires sont affichés dans le terminal, les réseaux sont simulés et les données de test sont stockées dans un répertoire temporaire.

Référence du comportement de scan pendant une connexion STA : [documentation officielle Espressif](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/network/esp_wifi.html#_CPPv416esp_wifi_connectv).

## Météo actuelle (0.6.7)

La ville est choisie dans l’onglet Météo. Le service appelle Open-Meteo avec `current=temperature_2m,weather_code` au démarrage puis toutes les dix minutes, y compris les nouvelles tentatives après échec. La même requête récupère les min/max du jour pour l’écran uniquement. L’écran affiche une icône, la condition actuelle, la température extérieure et les min/max du jour. Les valeurs sont conservées au maximum trente minutes ; en cas d’échec ou de coupure, une valeur en cache est signalée par `~` à l’écran et omise de MQTT. Un changement de ville invalide immédiatement le cache.

Référence : [API Open-Meteo](https://open-meteo.com/en/docs).

## Adresse locale (0.6.1)

L’adresse par défaut est `http://thermostat.local`. Elle est indépendante de l’identifiant MQTT, qui reste unique par carte par défaut. L’onglet Wi-Fi permet de changer le nom local sans relancer la connexion Wi-Fi : `thermostat-salon` ou `thermostat-chambre`, par exemple. Le nom est enregistré dans `wifi.hostname` (1–63 caractères : lettres minuscules, chiffres, tirets, sans point, sans tiret au début ou à la fin).

Le service HTTP est annoncé sur mDNS. En cas de doublon détecté, le résolveur Espressif peut renommer un appareil en `thermostat-2`, puis `thermostat-3`. Ces noms automatiques ne sont pas un identifiant permanent par pièce ; des noms configurés explicitement sont préférables. Le portail expose le nom mDNS effectivement utilisé dans `/api/status` (`wifi.hostname`), ainsi que l’IP locale. La page est accessible sur le même réseau ; les réglages nécessitent toujours d’ouvrir le mode Connexion et de saisir le code de l’écran.

Référence de résolution des conflits : [sources officielles Espressif](https://github.com/espressif/esp-protocols/blob/master/components/mdns/mdns_receive.c#L150). Le comportement multi-appareils et l’accès `.local` restent à vérifier sur le matériel après rebranchement USB.

## Home Assistant via MQTT

Configurer un broker Mosquitto et l’intégration MQTT dans Home Assistant, puis saisir les coordonnées de ce même broker et un compte dédié au thermostat dans l’onglet Serveur du portail. Choisir le port, TLS et le certificat CA selon la configuration du broker. La découverte automatique Home Assistant n’est pas encore émise par ce firmware ; les entités peuvent être ajoutées manuellement dans l’intégration MQTT.

Préfixe de topics par défaut : `thermostat/<identifiant MQTT>/`, remplaçable dans l’onglet Serveur. Les suffixes `temperature` et `humidity` publient des nombres ; `heating/state` publie `ON`/`OFF` ; `setpoint/state` publie la consigne et `setpoint/set` reçoit une nouvelle consigne numérique de 7 à 28 °C par pas de 0,5 °C. `availability` publie `online`/`offline`. L’identifiant par défaut de la carte testée est `thermostat-268410` ; changer le nom `.local` ne change pas ces topics.

Références : [intégration MQTT et ajout d’un appareil](https://www.home-assistant.io/integrations/mqtt/), [entité thermostat MQTT](https://www.home-assistant.io/integrations/climate.mqtt/). Les contrôles natifs MQTT comportent toujours l’échec connu documenté dans `docs/status.md` ; le fonctionnement avec un broker réel sur l’ESP32 nécessite son essai propre.

## Modales et résultats d’opérations (0.6.2)

Les recherches Wi-Fi et de villes, la connexion au Wi-Fi, les tests Shelly/MQTT et l’installation du watchdog ouvrent une modale. Le bouton Fermer reste désactivé pendant l’opération ; Échap ne ferme pas la modale pendant ce travail. Le résultat réel est ensuite affiché (succès ou échec, détail) et reste visible jusqu’à la fermeture volontaire. Le test/connexion MQTT est également suivi lors de l’enregistrement avec MQTT activé.

Les routes POST de travaux réseau renvoient un `operation_id`. `GET /api/operations/<id>` renvoie `pending`, `running`, `success` ou `error`, avec le type, le détail et le nombre de résultats pour les recherches. L’accès nécessite la session du portail. Huit résultats sont conservés en mémoire. Les annulations et changements de configuration produisent aussi un résultat terminal. Le suivi se base sur l’identifiant de la demande plutôt que sur l’état courant de la connexion, afin d’éviter de confondre deux essais successifs.

Le navigateur laisse jusqu’à soixante secondes pour recevoir le résultat et reprend ses lectures après une interruption transitoire du Wi-Fi. Une réponse manquante ou une session expirée est présentée comme une opération non confirmée ; elle n’est pas assimilée à une connexion réussie. Le bilan standard et les listes sont actualisés après le résultat.


## État de connexion et veille de l’écran

Quand le thermostat est déjà connecté, l’écran Connexion navigateur et l’onglet Wi-Fi indiquent le SSID et l’adresse locale effective (`thermostat.local` par défaut). Sinon les indications de connexion au point d’accès sont conservées.

Après deux minutes sans interaction, le rétroéclairage passe de 80 % à environ 16 %. Après cinq minutes, il s’éteint. Un toucher, une rotation ou un appui sur la molette rétablit immédiatement la luminosité et remet le délai à zéro. Si l’écran est assombri ou éteint, le premier toucher sert uniquement au réveil : tout le geste, jusqu’au relâchement, est ignoré par l’interface. Le toucher suivant fonctionne normalement. Le chauffage, la sonde et les services réseau continuent de fonctionner pendant la veille.


## OpenSensor Cloud

Pour `mqtt.opensensorcloud.com`, le firmware utilise un profil de télémétrie : JSON de mesures, consigne, état Shelly et météo toutes les cinq secondes sur `<préfixe>/telemetry`, sans messages retained, testament MQTT, topics annexes. Une souscription au seul topic `<préfixe>/commands` reçoit les commandes avec les nouvelles ACL OpenSensor Cloud. Température et humidité sont omises si la sonde est indisponible ; la consigne et les états restent transmis. Les autres brokers conservent leurs topics et leurs commandes de consigne, avec un topic JSON `telemetry` supplémentaire. Les publications ESP32 utilisent le QoS 0 pris en charge par PubSubClient.

Avec le point d’accès fourni par l’utilisateur : port 1884, TLS désactivé ; le préfixe est `osc/test/<identifiant du compte>`, sans `/telemetry` final. L’utilisateur et le mot de passe restent ceux du compte OpenSensor. Ce point d’accès transmet les identifiants sans chiffrement. Ces paramètres ne sont pas appliqués automatiquement aux autres brokers.


La télémétrie périodique est un JSON plat contenant `temperature`, `humidity` si la sonde répond, `setpoint`, `heating_requested` et `relay_on` lorsque l’état réel du relais est connu (omis sinon). Lorsque la météo actuelle est disponible et non signalée comme cache, `weather_temperature` et `weather_condition` sont ajoutés à plat. Les métadonnées météo, prévisions min/max et champs `sensor_online`, `shelly_online`, `shelly_state` sont supprimés des messages périodiques.

Les changements de disponibilité de la sonde produisent `sensor_unavailable` / `sensor_restored`. Les changements de connexion ou d’état Shelly produisent `shelly_changed` avec `online` et `state`. Pour les brokers classiques, ces messages ponctuels ont la forme `{"events":[{"type":"sensor_unavailable"}]}` sur `<préfixe>/events` ; pour le profil OpenSensor Cloud, ils sont publiés à plat (`sensor_event`, `shelly_event`, `shelly_online`, `shelly_state`) sur `<préfixe>/telemetry`. L’état initial Shelly est annoncé une fois après connexion MQTT ; les événements sont évalués à la cadence de publication (5 secondes).


## Accès direct (0.6.8)

Un appui depuis le cadran ouvre directement Connexion navigateur, sans menu Réglages intermédiaire. Un nouvel appui ferme le portail et revient au cadran. L’expiration du portail revient également au cadran. La configuration Wi-Fi sur écran reste disponible dans la simulation dédiée, sans menu intermédiaire.


## Sauvegarde et reconnexion (0.6.10)

Le portail confirme « Configuration enregistrée en mémoire » uniquement après le retour positif du stockage. Une erreur de sauvegarde laisse l’état non enregistré et déclenche une nouvelle tentative après trois secondes, avec la configuration la plus récente. Sur ESP32, l’écriture NVS est vérifiée par relecture exacte, sans journaliser les identifiants. Le mot de passe vide dans le formulaire conserve le secret déjà enregistré.

Au démarrage, le thermostat charge sa configuration et tente le Wi-Fi enregistré. Il réessaie toutes les trente secondes si nécessaire, sans bloquer la régulation. L’écran indique « WI-FI EN COURS » pendant la reconnexion. Les journaux de diagnostic indiquent si une configuration Wi-Fi a été chargée, sans exposer de mot de passe.

## Commandes MQTT

La consigne et les modes `auto`, `eco`, `confort` sont décrits dans [le protocole de commandes](mqtt-commands.md). La télémétrie inclut désormais le champ `mode`.
