# Support mural paramétrique — prototype à mesurer

![Aperçu du support](apercu-support.png)

**Ce modèle est une proposition mécanique, pas une pièce dont l'ajustement à la carte a été vérifié.** Il suppose une base fermée, cylindrique et fixe. Le diamètre total annoncé de l'appareil ne donne pas le diamètre de cette base. Ne pas serrer la couronne rotative ou une partie qui s'enfonce avec le bouton.

## Fichiers

- `support-mural-provisoire.stl` : support à imprimer, coordonnées en **mm**.
- `bague-essai.stl` : gabarit d'ajustement de 3 mm de haut, à imprimer en premier.
- `support-mural.blend` : scène Blender avec le support réel, la bague masquée et l'éclairage.
- `generate.py` : générateur paramétrique, Blender 5.0.1 utilisé pour les exports fournis.
- `apercu-support.png` : rendu du modèle réel, sans représentation fictive du thermostat.
- `validation.json` : contrôle indépendant des triangles des STL exportés (arêtes fermées, volume, dimensions), sans validation d’ajustement.

## Cotes provisoires fournies

| Paramètre | Valeur |
|---|---:|
| Diamètre supposé de la coque fixe | 79 mm — **à remplacer par la mesure** |
| Jeu diamétral | 0,6 mm, soit 0,3 mm par côté |
| Diamètre intérieur du logement | 79,6 mm |
| Hauteur de prise sur la coque fixe | 8 mm — **à vérifier** |
| Épaisseur des parois / de la semelle | 4 / 4 mm |
| Encombrement total | 119,6 × 86,7 × 12 mm |
| Entraxe des deux vis murales | 103,6 mm |
| Trous muraux | Ø 4,5 mm, fraisure Ø 9 mm à 90° |
| Trois avant-trous radiaux | Ø 2,6 mm, à tarauder M3 |
| Sortie basse des câbles | largeur 18 mm |
| Ouverture centrale arrière | Ø 61,6 mm |

## Mesures nécessaires avant adaptation

1. Diamètre de la **coque fixe** à l'endroit où sera posé le collier ; vérifier si elle est réellement cylindrique ou conique.
2. Hauteur disponible sur cette partie fixe, en laissant une marge sous la couronne mobile, y compris pendant une pression complète du bouton.
3. Position et dimensions des connecteurs, et dégagement nécessaire pour leurs fiches et les coudes des câbles.

Si la partie fixe n'offre pas cette surface de prise, changer le principe de retenue ; ne pas serrer simplement la couronne pour compenser. Les trois trous arrière M3 visibles sur la notice ne sont pas utilisés : leur entraxe et leur profondeur ne sont pas connus.

## Ajustement et génération

Exemple **illustratif** pour une base mesurée de 75 mm et une prise fixe de 6 mm :

```sh
/Applications/Blender.app/Contents/MacOS/Blender --background \
  --python hardware/enclosure/wall-mount/generate.py -- \
  --base-diameter 75 --grip-height 6 --clearance 0.6 \
  --out /tmp/thermostat-support-75
```

La génération vérifie que les volumes sont positifs et les maillages fermés avant export. Les dimensions STL sont en millimètres ; ne pas importer le modèle à l'échelle mètres dans le trancheur. La scène Blender utilise 1 unité = 1 mm.

## Impression et montage envisagés

- PETG, couches de 0,2 mm, 4 périmètres et environ 30 % de remplissage : point de départ à valider avec l'imprimante.
- Imprimer la semelle à plat sur le plateau, collerette vers le haut. Les petits trous horizontaux peuvent nécessiter un nettoyage/perçage après impression ; la géométrie n'a pas été testée sur une imprimante.
- Imprimer d'abord la petite bague ; elle vérifie le diamètre, pas la tenue mécanique complète.
- Deux vis murales à tête fraisée Ø 4 mm et chevilles adaptées au mur. Trois vis M3 courtes, idéalement à bout nylon ou avec petites protections souples, pour retenir doucement la coque. Prévoir le taraudage des avant-trous ; ne pas forcer une vis vers un circuit ou un connecteur.
- Fixer la semelle au mur, orienter les câbles, insérer la base et serrer seulement jusqu'au contact. La retenue repose sur le frottement : vérifier la tenue avant montage définitif.
- Vérifier toute la rotation et l'appui complet. La pièce ne doit ni frotter sur la molette, ni maintenir le bouton enfoncé, ni obstruer les connecteurs ou les aérations.
- Garder la sonde de température à distance de l'électronique et de son air chaud. Ce support est prévu pour l'écran alimenté en USB 5 V, pas pour loger le Shelly ou du câblage secteur.

## Validation effectuée

Les deux modèles ont un volume positif et aucune arête non-manifold avant export STL. Le rendu a été inspecté. L'ajustement réel, la résistance du serrage, l'accès aux prises et l'impression restent à vérifier après réception des mesures.
