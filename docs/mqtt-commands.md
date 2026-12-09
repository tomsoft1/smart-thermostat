# Consigne et modes par MQTT

La consigne et le mode sont indépendants. `auto` régule autour de la dernière consigne avec la sonde ; `eco` force l’ordre fil pilote Éco et `confort` force Confort. Le thermostat local du radiateur conserve ses limites. Sans sonde, `auto` conserve le repli Confort ; il ne peut pas réguler une température non mesurée.

La consigne accepte 7 à 28 °C par pas de 0,5 °C. Changer la consigne ne quitte pas un mode forcé : envoyer `auto` pour reprendre la régulation. Consigne et mode sont sauvegardés en NVS sur l’ESP32. Une action locale de marche/arrêt reprend la main sur le mode forcé.

## Topics directs, broker classique

| Topic | Message |
|---|---|
| `<préfixe>/setpoint/set` | `20.5` |
| `<préfixe>/mode/set` | `auto`, `eco` ou `confort` |

Publier sans retained (`mosquitto_pub` sans `-r`). Les souscriptions utilisent QoS 1 ; les publications de télémétrie ESP32 restent en QoS 0.

## Enveloppe générique, OpenSensor Cloud ou broker classique

Le thermostat écoute `<préfixe>/commands` :

```json
{"command":"setpoint","value":20.5}
```

```json
{"command":"mode","value":"auto"}
```

OpenSensor Cloud utilise `osc/<organisation>/<device>/commands`. La plateforme ajoute `id` et `expiresAt` (époque Unix, secondes, validité 30 secondes), publie en QoS 1 sans retained et limite l’abonnement du device à son propre topic. L’horloge NTP doit être synchronisée pour accepter une commande datée. Les valeurs inconnues, périmées, hors limites ou mal typées sont rejetées.

Le préfixe du thermostat doit correspondre au préfixe canonique OpenSensor Cloud, sans `/telemetry`. La version serveur incluant les nouvelles ACL et la fonction de commandes doit être déployée avant utilisation. Le token device reçoit les commandes ; l’envoi depuis la plateforme utilise une session ou un token API personnel avec rôle éditeur au minimum, jamais le token du device.

La télémétrie contient `mode`, `setpoint` et `heating_requested` ; `relay_on` n’est présent que si le Shelly confirme son état. Une publication acquittée par le broker ne prouve pas l’application sur l’appareil : consulter la télémétrie. Le relais suit l’inversion configurée, par défaut OFF = Confort, ON = Éco.
