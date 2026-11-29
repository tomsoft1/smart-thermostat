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

Orange : température de consigne. Bleu : température mesurée. Les deux repères parcourent une échelle commune de 7 à 28 °C. La valeur numérique ambiante peut dépasser cette échelle ; le repère est borné. Une mesure invalide ou absente masque le repère bleu.

## Réglages

Le premier choix est **Connexion navigateur** : il affiche l'adresse, le nom du réseau et le code temporaire. Un appui ferme ce mode ; la session expire aussi après dix minutes. Sur ordinateur le portail utilise le port 8874 ; sur ESP32, le point d'accès de configuration utilise 192.168.4.1.

Le choix **Wi-Fi par molette** conserve une configuration autonome sans téléphone. Les 95 caractères ASCII imprimables et trois actions (`DEL`, `OK`, `X`) sont parcourus sur une roue. Treize voisins de la sélection sont affichés autour de l'écran ; le caractère actif est surligné en haut. Le mot de passe est visible en clair pendant la saisie, à la demande de l'utilisateur. Tourner sélectionne, appuyer ajoute ; les actions effacent le dernier caractère, connectent ou annulent. La saisie est vidée après tentative ou annulation, puis les identifiants sont gérés par le stockage de connexion.

La roue est un rendu LVGL réel ; ce n'est pas un élément HTML dessiné par le navigateur. Le portail web est une interface distincte pour les réglages détaillés.

## Tests visuels

```sh
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --240 --smoke
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --240 --connection --smoke
SDL_VIDEODRIVER=dummy ./build/lvgl/thermostat-lvgl --240 --password --smoke
```

Chaque commande écrit `build/lvgl-smoke.bmp`. `--password` prépare un exemple fictif « thermostat » pour inspecter la saisie visible. Ces modes de rendu n'ouvrent pas de serveur réseau et n'enregistrent aucun identifiant d'exemple.

## Portage ESP32

Voir [connexion et intégration](connection.md). Les appels LVGL restent sur une seule tâche : créer ThermostatScreen après les pilotes fabricant, transmettre les rotations à `screen.rotate()`, les appuis à `screen.press()`, et appeler `screen.render(controller.state())` puis `lv_timer_handler()` dans la boucle. Fournir une seule source de tick LVGL.

Les polices Montserrat 12, 20, 48 et LV_USE_FLOAT doivent être activées. Le profil desktop utilise des pixels ARGB8888 ; ne pas recopier sa profondeur de couleur, ses buffers ou sa taille d'allocation sur la carte sans valider les paramètres du pilote réel. Le profil ESP32 de services ne compile pas les pilotes d'affichage Elecrow.

Référence : [port PC officiel LVGL](https://github.com/lvgl/lv_port_pc_vscode).
