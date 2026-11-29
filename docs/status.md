# État du prototype — 29 novembre 2026

Instantané de développement enregistré à la demande de l'utilisateur.

## Disponible

- Moteur C++ local, simulateur console et écran LVGL partagé.
- Cadran consigne/ambiance, saisie du mot de passe en clair avec roue de caractères.
- Mode Connexion et portail navigateur Wi-Fi / Shelly / MQTT.
- Adaptateurs de services ESP32, authentification, stockage et watchdog Shelly.

## Dernières vérifications

- `make test` : réussi (régulation, persistance et parcours Wi-Fi).
- Compilation native CMake : réussie.
- CTest `connection-core` : réussi.
- Compilation `esp32-services-check` : réussie, sur cible ESP32-S3 générique de vérification.
- Construction de l'image LittleFS du portail : réussie.
- CTest `portal-integration` : échec dans la dernière exécution, à l'attente de télémétrie MQTT. Le moniteur se connecte au broker temporaire, mais le client du thermostat ne s'y connecte pas et reste « connecting ». Diagnostic à poursuivre avant de déclarer MQTT validé.

Le modèle Elecrow et ses pilotes restent à confirmer. Aucun essai radio ou électrique sur matériel réel n'est déclaré réalisé. Le profil de compilation générique n'est pas le firmware final de la carte Elecrow.
