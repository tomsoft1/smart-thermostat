# Architecture et décisions

`Controller` possède l'unique état métier, exposé en lecture seule. Les entrées passent par `setSetpoint`, `rotate`, `sample` et `tick`. Les vues et relais consomment ce même état. Le cœur n'inclut ni Arduino, ni LVGL, ni réseau.

`src/thermostat` : régulation. `src/storage` : persistance native par écriture temporaire puis renommage. `src/main.cpp` : composition, affichage console et relais simulé. `include/Thermostat.h` : contrats des futurs adaptateurs. On créera les autres modules lorsqu'ils auront une implémentation utile.

Valeurs initiales : 19 °C, plage 7–28 °C, pas 0,5 °C, hystérésis ±0,3 °C, intervalle minimal 60 s. Seuils stricts ; au seuil exact, conserver la demande précédente. La première décision valide est immédiate. Le délai concerne les changements de sortie ; il utilise des soustractions uint32_t compatibles avec le débordement de millis(). Les intervalles doivent rester inférieurs à la demi-plage du compteur et tick doit être appelé régulièrement.

Une mesure doit être finie, comprise entre −40 et 125 °C et 0–100 % HR, et dater au plus de 15 s. Une mesure refusée invalide immédiatement la sonde. En absence ou péremption, la demande devient fausse et la sortie revient à Confort, pour déléguer au thermostat interne du radiateur. Ce repli déroge explicitement au délai minimal. Il s'agit d'une décision de MVP à réexaminer pour le matériel ; Confort peut autoriser une chauffe même quand heatingRequested est faux. Au démarrage, même repli jusqu'à une mesure valide.

Avec inversion par défaut : demande → relais OFF ; pas de demande → ON. Sans inversion, demande → ON et Confort de repli → ON. Un relais simulé est un état logique, pas une confirmation de fonctionnement du radiateur.

La consigne chargée est validée ; un fichier absent ou invalide conserve 19 °C. Une erreur d'écriture est signalée au terminal, la valeur en RAM reste active. Sur ESP32, prévoir Preferences et une sauvegarde différée regroupant les crans pour limiter les écritures flash.

La future boucle coopérative devra lire l'encodeur et LVGL fréquemment, lancer SHT31 toutes les 5 s et appeler tick à chaque passage. Les transactions I²C devront avoir un timeout. Les futures communications Shelly seront isolées de l'UI. Aucun mode autre que la régulation manuelle n'est annoncé par ce MVP.

## Connexion et intégrations

ConnectionManager possède la configuration validée, le mode Connexion, les sessions, les états réseau et la file de commandes. ThermostatScreen et le portail lisent la même source ; ConnectionWifiService relie la configuration par molette à cette file. Le contrôleur garde l'état de régulation. Les commandes reçues par HTTP/MQTT sont validées et livrées à la boucle du contrôleur, sans écrire dans LVGL depuis un autre thread.

Sur ordinateur, NativeConnection lance un serveur HTTP et un worker séparés. Sur ESP32, EspConnectionRuntime utilise une tâche HTTP/DNS et une tâche d'entrées/sorties réseau. Les copies de configuration/état sous mutex sont courtes ; aucune transaction HTTP, connexion MQTT ou écriture de stockage n'a lieu sous ce mutex. Une révision de configuration invalide les opérations obsolètes restées en file.

ShellyLink est commun aux deux plateformes. Le transport HTTP diffère (libcurl sur PC, HTTPClient et digest SHA-256 sur ESP32). La vérification de l'état, la logique d'inversion et le watchdog sont donc partagés. Les pilotes de carte et l'acquisition physique restent séparés de ces services.
