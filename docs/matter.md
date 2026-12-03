# Thermostat Matter Wi-Fi — branche expérimentale

Cette intégration est développée dans le worktree `matter-thermostat`, branche `feat/matter`. Le profil dédié est **`elecrow-21-matter`**. La version installée sur le thermostat n’est pas remplacée par la création ou la compilation de ce worktree.

## Fonctions

- Appareil Matter **Thermostat**, chauffage uniquement : température ambiante, consigne et modes **Heat / Off**.
- Même régulation que la molette et MQTT ; commandes reçues via une boîte aux lettres atomique, appliquées par la boucle du contrôleur.
- Consigne **7–28 °C**, pas de **0,5 °C** ; les autres valeurs et les modes refroidissement/automatique sont refusés.
- Température Matter **nulle** si la sonde est indisponible : aucune température fictive n’est annoncée.
- Mode et consigne conservés en NVS ; l’activation du Shelly reste soumise au test/watchdog et au réarmement existants.
- Avec un câblage fil pilote Confort/Éco, **Off suspend la demande de chauffage et commande Éco**. Ce n’est ni une coupure secteur ni un ordre fil pilote Arrêt. Les protections et limites locales du radiateur restent actives.

Le modèle utilise `MatterThermostat` d’Arduino-ESP32 3.3.8. Son setter `setMode()` présente une incohérence avec le mode HeatingOnly dans cette version : l’intégration met à jour directement l’attribut `SystemMode`, en conservant la validation des commandes. Elle n’utilise pas la régulation simulée de l’exemple constructeur.

## Obtenir le QR code

1. Connecter le thermostat au même réseau local que le contrôleur Matter. Le Wi-Fi doit permettre IPv6 local et le multicast de découverte ; éviter un réseau invité isolant les appareils.
2. Appuyer sur la molette pour ouvrir **Connexion navigateur**.
3. Ouvrir le portail et saisir son code d’accès à quatre chiffres.
4. Aller dans l’onglet **Matter**, puis **Ouvrir l’appairage (5 minutes)**.
5. Scanner le QR dans l’application du contrôleur, ou saisir le code manuel Matter. Sur le même téléphone, le code manuel évite d’avoir à scanner son propre écran.
6. Fermer l’appairage une fois terminé.

Le QR est généré localement en SVG ; aucun service externe ne reçoit son contenu. Le PIN, le discriminateur et le sel de vérification sont créés aléatoirement pour cette carte et conservés dans le namespace `matter-setup`. Le service utilise un fournisseur de données commissionnables dédié et un vérificateur SPAKE2+ généré à partir de ces données. Le code Matter est distinct du code temporaire du portail.

Une fenêtre fermée empêche l’usage du QR pour un nouvel appairage. La fermeture du portail ferme également la fenêtre ouverte par cette interface. Les informations d’appairage ne sont pas incluses dans `/api/status` et ne sont consultables qu’en session authentifiée, pendant l’ouverture de la fenêtre.

Dans ce profil, un changement du nom local est appliqué au redémarrage pour conserver le résolveur mDNS utilisé par Matter.

Les identifiants Wi-Fi éventuellement fournis par le contrôleur pendant la mise en service sont validés puis sauvegardés par le gestionnaire commun. Un changement de réseau désarme la commande Shelly jusqu’à sa vérification sur ce réseau.

## Identité de développement

Le SDK précompilé fournit des **certificats d’attestation de test**, VID `0xFFF1` / PID `0x8000`. Les codes d’installation sont propres à la carte, mais cela ne constitue pas une certification Matter ou Works with Alexa. Un contrôleur peut demander une validation d’appareil non certifié, ou refuser cette identité. L’acceptation réelle par Alexa n’est pas encore vérifiée. Ne pas présenter ce prototype comme un produit certifié.

## Construire

Depuis ce worktree, avec PlatformIO Core ≥ 6.1.19 :

```sh
pio run -e elecrow-21-matter
pio run -e elecrow-21-matter -t buildfs
```

Artefacts dans `.pio/build/elecrow-21-matter/` : `firmware.bin`, `partitions.bin`, `bootloader.bin`, `littlefs.bin` et image de fabrication combinée. Le profil de la version stable reste `elecrow-21`.

## Premier essai matériel et retour arrière

**Le partitionnement Matter est différent.** Ne pas flasher uniquement l’application lors du premier passage : utiliser le profil Matter pour transférer aussi la table de partitions, puis LittleFS. Ne pas utiliser `erase-flash`, car cela effacerait la configuration d’origine.

```sh
pio device list
pio run -e elecrow-21-matter -t upload --upload-port PORT_USB
pio run -e elecrow-21-matter -t uploadfs --upload-port PORT_USB
pio device monitor --port PORT_USB --baud 115200
```

L’adresse de l’application reste **0x10000**, LittleFS **0xA10000**. La zone NVS stable à **0x9000**, taille **0x5000**, est conservée comme `nvs_legacy` et n’est jamais effacée ou écrite par la migration. Une nouvelle NVS de **256 Kio** à **0xB00000** contient configuration et associations Matter. Au premier démarrage, les identifiants, la consigne et le mode existants sont importés dans cette nouvelle zone avant de démarrer la régulation.

Pour revenir à la version stable, reconstruire/téléverser depuis son checkout avec le profil `elecrow-21`, table de partitions et LittleFS compris, sans effacement complet. La configuration d’origine est alors relue ; les changements faits seulement dans la NVS Matter ne sont pas recopiés dans la zone stable.

## Mémoire et validations

Le firmware expérimental construit le 2 décembre 2026 occupe environ **2,9 Mo de flash** et **116 Ko de RAM statique**. Ce dernier chiffre n’inclut pas les allocations dynamiques de Matter, BLE, TLS ou de l’écran. Le tampon graphique du profil Matter utilise la PSRAM afin de réserver la RAM interne à la radio. Les allocations ordinaires préfèrent la PSRAM dès le démarrage des services ; les besoins internes du DMA et de la radio restent en RAM interne.

L’onglet Matter expose la RAM interne libre et son plus grand bloc après démarrage. Il faut mesurer ces valeurs durant l’appairage réel et avec MQTT actif avant d’évaluer la marge mémoire.

Vérifié sur ordinateur :

- compilation du firmware Matter et de LittleFS ;
- validation des consignes, modes et boîtes aux lettres de commandes ;
- suspension de régulation, y compris sans sonde ;
- persistance/validation du Wi-Fi provisionné et protection des endpoints d’appairage ;
- tests météo, clavier tactile, régulation et portail HTTP ;
- affichage du QR local et du code manuel, puis retrait à la fermeture, dans une simulation du navigateur.

Vérifié sur la DHE03921D le 3 décembre 2026 après réinstallation : capture de 110 secondes sans redémarrage ni échec d’allocation, démarrage effectif de Matter, configuration Wi-Fi relue et connexion rétablie, portail accessible par `thermostat.local` (HTTP 200), connexion par code à quatre chiffres, MQTT connecté, météo HTTPS à jour. Deux cycles d’ouverture/fermeture de l’appairage ont fourni un QR SVG et un code manuel, sans redémarrage. La RAM interne libre mesurée par l’API était d’environ 23–24 Ko au repos et 22 Ko pendant les fenêtres d’appairage.

Restent à vérifier : appairage PASE puis sessions CASE avec un contrôleur réel, reprise après coupure et commandes vocales Alexa. L’identité d’attestation reste celle de développement du SDK ; l’ouverture d’une fenêtre n’établit pas à elle seule une compatibilité avec tous les contrôleurs.

```sh
make test
cmake -S . -B build/native
cmake --build build/native -j4
ctest --test-dir build/native -R '^(matter|connection-core|weather|touch-keyboard)$' --output-on-failure
./build/native/portal-tests
python3 test/preview_matter.py
```

La dernière commande ouvre une fixture locale sur `http://127.0.0.1:18879`, code `0000`. Elle n’utilise aucun compte ou appareil réel. Le test MQTT natif complet conserve son problème connu documenté dans `status.md` et n’est pas présenté ici comme validé.

## API et sources

| Route | Usage |
|---|---|
| `GET /api/status` | état Matter, fenêtre ouverte, association et mémoire ; aucun code |
| `POST /api/matter/open` | ouvrir une fenêtre de cinq minutes, suivi par identifiant d’opération |
| `POST /api/matter/close` | fermer la fenêtre |
| `GET /api/matter/pairing` | code manuel et QR SVG ; session et fenêtre ouverte obligatoires |

- [Espressif : MatterThermostat](https://docs.espressif.com/projects/arduino-esp32/en/latest/matter/ep_thermostat.html)
- [Amazon : catégories Matter, dont thermostat](https://developer.amazon.com/docs/alexaplus/smarthome/supported-matter-device-categories)
- Générateur QR Nayuki sous licence MIT déjà fourni par LVGL 9.1.0 ; aucun second encodeur ni service web externe n’est ajouté.

## Incident matériel du 3 décembre 2026

Une capture série a confirmé un `LoadProhibited` dans l’allocateur mémoire pendant `BLEManagerImpl::InitESPBleLayer` / `esp_bt_controller_init`. Une version sans Matter a temporairement été réinstallée pour stabiliser l’appareil, **application seule à 0x10000**, en conservant la table Matter et sa partition NVS contenant les réglages actuels. Il ne faut pas remplacer cette table par la table standard sans migration des réglages. Matter corrigé a ensuite été réinstallé ; l’appairage avec un contrôleur reste non validé. Journal local : `build/matter/reboot-diagnostic.log`.

### Cause identifiée et correctif BLE

Dans Arduino Core 3.3.8, `initArduino()` appelle `esp_bt_controller_mem_release(ESP_BT_MODE_BTDM)` si `btInUse()` est faux. Le binaire initial ne comportait aucun constructeur déclarant Bluetooth utilisé : la dépendance CHIP précompilée ne positionnait pas `_btLibraryInUse`. Le contrôleur BLE réinitialisait ensuite ses sections dans une zone déjà rendue au tas (la trace montrait une adresse `0xa5a5a5a5`, motif de pile FreeRTOS).

Le service Matter inclut désormais `esp32-hal-bt-mem.h`, dont le constructeur conserve cette mémoire avant `app_main`. Aucun changement du SDK installé n’est requis. La présence de `_setBtLibraryInUse` a été vérifiée dans le binaire corrigé. Voir [l’explication et le correctif recommandé par Espressif](https://github.com/espressif/arduino-esp32/issues/12371) (ticket #12371). Une vérification d’intégrité mémoire est journalisée avant le démarrage de Matter.

Après conservation de la mémoire Bluetooth, le premier essai a montré un second défaut : `BLE_INIT: Malloc failed` puis un pointeur nul dans `ble_gatts_count_cfg`. L’intégrité du tas était correcte avant Matter, mais il ne restait que 39 416 octets internes. Le profil Matter réduit donc les deux tampons DMA RGB de 20 à 5 lignes (28 800 octets libérés) ; un essai a également déplacé la pile HTTP de 12 Kio en PSRAM. La configuration finale conserve les piles HTTP et IO en RAM interne, et déplace plutôt les allocations de l’hôte NimBLE et de TLS en PSRAM. Les réglages du profil sans Matter sont conservés.

Les allocations ordinaires, y compris les petites structures Matter, préfèrent également la PSRAM (`heap_caps_malloc_extmem_enable(0)`). Les allocations explicites `MALLOC_CAP_INTERNAL` du SDK radio ne changent pas. Un callback sans allocation journalise la taille, les capacités et la mémoire restante lors d’un échec d’allocation.

Le SDK Arduino précompilé impose `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL`. Le profil Matter utilise donc un script de liaison pour rediriger uniquement `bt_osi_mem_calloc` / `bt_osi_mem_malloc` vers la PSRAM, conformément à la stratégie NimBLE EXTERNAL documentée par Espressif. Les références du fichier map ont été examinées : ces fonctions servent l’hôte NimBLE ; les fonctions `*_internal`, le contrôleur BLE et les allocations DMA restent inchangés. Le correctif est limité à Core 3.3.8 par une assertion de compilation : toute montée de version impose de réexaminer les allocateurs et les références du fichier map. Les libérations utilisent l’allocateur heap_caps commun, compatible avec les deux types de RAM.

La mémoire TLS est configurée avant toute initialisation réseau via l’API officielle `mbedtls_platform_set_calloc_free`, vers `heap_caps_calloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)` / `heap_caps_free`. Le SDK conserve ses allocations DMA explicites en interne.

Matter remplace aussi le nom mDNS partagé par l’adresse MAC (`C49E7E268410.local` sur la carte testée). Le backend rétablit le nom configuré avec `mdns_hostname_set`, sans appeler `MDNS.end()` ni détruire les services Matter.

## Changement de réseau Wi-Fi

Les tentatives automatiques et manuelles annulent désormais explicitement une association en cours avant de remplacer la configuration station. Arduino Core 3.3.8 ne déconnecte automatiquement que les stations déjà connectées ; autrement `esp_wifi_set_config` peut échouer avec `ESP_ERR_WIFI_STATE` et maintenir la précédente tentative. L’auto-reconnexion est désactivée pendant l’annulation puis réactivée après `WiFi.begin`. Le test manuel vérifie également le SSID connecté avant de déclarer le succès.

Les logs USB indiquent le SSID tenté, le motif numérique des déconnexions, puis l’IP DHCP, le canal et le RSSI, sans mot de passe. Validation matérielle le 3 décembre : association WPA2 sur un autre réseau 2,4 GHz, DHCP obtenu, portail HTTP accessible par IP (200), publications MQTT émises et Matter démarré ; 55 secondes sans plantage. Le nom `.local` dépend aussi du passage de mDNS entre les sous-réseaux.
