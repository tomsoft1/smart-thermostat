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

Le firmware expérimental construit le 2 décembre 2026 occupe environ **2,9 Mo de flash** et **116 Ko de RAM statique**. Ce dernier chiffre n’inclut pas les allocations dynamiques de Matter, BLE, TLS ou de l’écran. Le tampon graphique du profil Matter utilise la PSRAM afin de réserver la RAM interne à la radio. Les allocations ordinaires de plus de 1 Kio peuvent utiliser la PSRAM dès le démarrage des services ; les besoins internes du DMA et de la radio restent en RAM interne.

L’onglet Matter expose la RAM interne libre et son plus grand bloc après démarrage. Il faut mesurer ces valeurs durant l’appairage réel et avec MQTT actif avant d’évaluer la marge mémoire.

Vérifié sur ordinateur :

- compilation du firmware Matter et de LittleFS ;
- validation des consignes, modes et boîtes aux lettres de commandes ;
- suspension de régulation, y compris sans sonde ;
- persistance/validation du Wi-Fi provisionné et protection des endpoints d’appairage ;
- tests météo, clavier tactile, régulation et portail HTTP ;
- affichage du QR local et du code manuel, puis retrait à la fermeture, dans une simulation du navigateur.

À vérifier sur la carte : démarrage/migration NVS, appairage PASE puis sessions CASE avec un contrôleur réel, reprise après coupure, mémoire durant BLE/TLS, coexistence mDNS/portail/MQTT et commandes vocales Alexa. **Flash effectué le 2 décembre 2026 sur la DHE03921D.** Le démarrage de l’écran, du tactile, de la sonde SHT31 et des services réseau a été vérifié sans plantage pendant 35 secondes. La configuration Wi-Fi est relue ; la connexion au réseau enregistré et le démarrage effectif de Matter restent à vérifier avant tout essai d’appairage.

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

Une capture série a confirmé un `LoadProhibited` dans l’allocateur mémoire pendant `BLEManagerImpl::InitESPBleLayer` / `esp_bt_controller_init`. La cause exacte de la corruption mémoire reste à établir. Pour stabiliser l’appareil, le profil sans Matter est réinstallé **application seule à 0x10000**, en conservant la table Matter et sa partition NVS contenant les réglages actuels. Il ne faut pas remplacer cette table par la table standard sans migration des réglages. L’appairage Matter reste non validé. Journal local : `build/matter/reboot-diagnostic.log`.
