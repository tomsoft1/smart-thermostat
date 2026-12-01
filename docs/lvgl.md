# Interface LVGL partagée

Le dessin de l'écran est défini dans `src/ui/ThermostatScreen.cpp`, sans SDL ni Arduino. Le port natif utilise SDL uniquement pour la fenêtre et les événements souris/clavier. Le même code de dessin est destiné au firmware ESP32 une fois ses pilotes LCD et tactiles confirmés. LVGL 9.1.0 est fixé par version et empreinte dans CMake.

## Essayer

`make lvgl` compile et ouvre une fenêtre de 480 × 480. `./build/lvgl/thermostat-lvgl --240` vérifie le rendu à 240 × 240. Les coins noirs représentent les pixels extérieurs à la dalle ronde.

- Molette / flèches : modifier la consigne hors menu, sélectionner une option dans un menu.
- Appui tactile simulé / Entrée : valider.
- `+` ou `=` / `-` : température ambiante simulée.
- `F` : retirer/rétablir la sonde.
- Espace : avancer de 60 s, avec mesures intermédiaires.
- Échap : quitter.

La mesure est rafraîchie toutes les cinq secondes ; les changements de consigne sont sauvegardés après une seconde sans rotation, ou à la fermeture. Les valeurs du portail et du cadran sont partagées avec le moteur C++.

## Cadran

La jauge épaisse couvre **−5 à +40 °C**, avec dégradé continu bleu → cyan → vert → ambre → rouge et graduations chiffrées tous les 5 °C. Le gros repère cerclé indique la consigne ; le petit repère et le filet cyan indiquent la mesure. La consigne centrale est agrandie. L’humidité relative mesurée par la SHT31 est affichée en pourcentage sous l’état du chauffage, en Montserrat 20 sur la dalle 480 × 480. La plage de réglage reste 7–28 °C. Une mesure hors de l’échelle conserve sa valeur numérique, avec repère borné ; une sonde absente masque le repère de mesure.

## Réglages

Le premier choix est **Connexion navigateur** : il affiche l'adresse, le nom du réseau ouvert et le code navigateur temporaire à quatre chiffres. Un appui ferme ce mode ; la session expire aussi après dix minutes. Sur ordinateur le portail utilise le port 8874 ; sur ESP32, le point d'accès de configuration utilise 192.168.4.1.

Les listes de réglages et de réseaux montrent l’option précédente, la sélection en surbrillance et l’option suivante. Une animation verticale de 150 ms accompagne chaque cran ; les choix trop longs défilent horizontalement.

Le choix **Wi-Fi sur cet ecran** conserve la sélection du réseau à la molette, puis affiche un clavier tactile AZERTY pour le mot de passe. Le champ visible utilise Montserrat 32 sur l’écran 480 × 480 et défile horizontalement avec le curseur. Les touches `ABC`/`abc` changent la casse ; `123`, `2/2` et `1/2` donnent accès aux chiffres et à tous les symboles ASCII imprimables. La barre d’espace, les flèches, l’effacement, `OK` et la croix servent à éditer, se connecter ou annuler. Le mot de passe reste en clair, avec une limite de 63 caractères et un minimum de huit caractères pour se connecter.

Dès l’appui sur une touche, une bulle agrandie affiche la sélection au-dessus du doigt. Le glissement maintenu change la sélection, y compris après sortie puis retour sur le clavier. Seule la touche sous le doigt au relâchement est saisie ; relâcher à l’extérieur annule. Les espaces entre touches choisissent la touche la plus proche. La lecture tactile se fait toutes les 10 ms ; le rafraîchissement LVGL est demandé toutes les 16 ms pendant la saisie, selon le temps de rendu disponible.

La molette déplace le curseur dans ce champ ; un appui valide la connexion. Le clavier et son champ n’envoient pas leurs clics au menu parent. Le texte du modèle et du champ tactile est effacé après validation ou annulation. Aucun mot de passe n’est écrit dans les journaux.

Le clavier est un widget LVGL partagé par le simulateur et le firmware ESP32. Le portail web reste une interface distincte pour les réglages détaillés.

## Tests visuels

```sh
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --240 --smoke
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --240 --connection --smoke
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --240 --password --smoke
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --key-preview --smoke
```

Chaque commande écrit `build/lvgl-smoke.bmp`. `--password` prépare un exemple fictif « thermostat » pour inspecter la saisie visible. Ces modes de rendu n'ouvrent pas de serveur réseau et n'enregistrent aucun identifiant d'exemple.

## Portage ESP32

Voir [connexion et intégration](connection.md). Les appels LVGL restent sur une seule tâche : créer ThermostatScreen après les pilotes fabricant, transmettre les rotations à `screen.rotate()`, les appuis à `screen.press()`, et appeler `screen.render(controller.state())` puis `lv_timer_handler()` dans la boucle. Fournir une seule source de tick LVGL.

Les polices Montserrat 12, 20, 32, 48 et LV_USE_FLOAT doivent être activées. Le profil desktop utilise des pixels ARGB8888 ; ne pas recopier sa profondeur de couleur, ses buffers ou sa taille d'allocation sur la carte sans valider les paramètres du pilote réel. Le profil ESP32 de services ne compile pas les pilotes d'affichage Elecrow.

Référence : [port PC officiel LVGL](https://github.com/lvgl/lv_port_pc_vscode).

## Réactivité sur DHE03921D

Le dégradé est calculé une fois au démarrage dans une image RGB565 en PSRAM. Les rafraîchissements recopient cette image, sans recalculer 90 arcs. Le repère de consigne est invalidé uniquement lorsque la valeur change. Le pilote utilise un tampon de dessin interne de 38 400 octets avec vidage synchrone ; la mémoire générale LVGL reste en PSRAM pour conserver de la place aux services réseau.

La mesure série `[render]` chronomètre un redessin complet au démarrage. Sur la carte testée le 1 décembre 2026 : environ 771 ms avant optimisation, 224 ms avec cache, puis 187 ms avec tampon interne. Cette mesure est un redessin complet, pas une fréquence d'animation garantie. Les lignes `[health]` indiquent aussi le temps maximal de traitement LVGL des dix dernières secondes.

La molette DHE03921D présente un cran à chaque demi-cycle quadrature (états 00 et 11), soit deux transitions valides par cran. Le décodeur compte ces demi-cycles et filtre les retours de contact. Un cran décodé modifie la consigne de 0,5 °C dans la plage 7–28 °C. Les tests couvrent les deux sens et les rebonds.

Le test natif `touch-keyboard` envoie des appuis et relâchements via une entrée pointeur LVGL pour vérifier la saisie AZERTY, la casse, les symboles, l’effacement, la validation et l’annulation, sans connexion à un réseau réel.

## Bloc météo

Quand la météo est activée dans le portail, un bloc est affiché juste sous la grande température de consigne. Un pictogramme vectoriel (soleil, éclaircies, nuage, pluie, neige, brouillard ou orage) accompagne trois lignes Montserrat 20 sur la dalle 480 × 480 : condition actuelle, `Dehors 12.5°C` et `Min 8° Max 14°`, par exemple. La consigne est affichée en grand sans libellé. Le bloc météo est centré selon la largeur réellement occupée par son pictogramme et ses textes. La ligne Ambiance est légèrement remontée et l’humidité est centrée juste en dessous, en Montserrat 20 sur la dalle 480 × 480 ; l’état du chauffage reste en bas.

`~` signale une météo récente en cache, `Meteo indisponible` un défaut sans météo valable. Ce bloc est masqué quand la fonction est désactivée. Il est distinct de la mesure de la SHT31 et ne modifie pas la régulation. Les pictogrammes sont dessinés par LVGL et ne nécessitent ni image téléchargée ni police d’emojis.

Aperçu avec une prévision fictive de mise en page : `SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --weather --smoke`. Les prévisions réelles du simulateur proviennent du même service que le firmware après configuration dans le portail.
