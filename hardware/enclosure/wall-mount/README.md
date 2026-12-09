# Support mural par les trois fixations arrière M3

![Support à trois plots arrière](apercu-support.png)

Cette version **remplace le premier collier de serrage**. La platine se visse aux **trois fixations M3 du fond de l'écran**, puis au mur par deux oreilles accessibles. Une **jupe périphérique de 20 mm**, au-dessus de la semelle de 5 mm, enveloppe maintenant la partie électronique. Elle ne serre pas la couronne et ne doit pas gêner la rotation ou la pression du bouton. Une ouverture basse permet de sortir les câbles et quatre fentes de 3 × 8 mm assurent une ouverture de ventilation.

## Fichiers à utiliser

- `support-arriere-m3.stl` : pièce principale à imprimer, dimensions en **mm**.
- `support-arriere-m3.step` : solide CAD modifiable dans FreeCAD, Fusion, etc.
- `gabarit-fixations-m3.stl` : petit gabarit de 2 mm d'épaisseur à essayer d'abord, pour vérifier les trois trous sur le matériel réel.
- `gabarit-fixations-m3.step` : version CAD du gabarit.
- `gabarit-1-1.svg` : plan des trous à taille réelle avec carré de calibration de 20 mm. Imprimer à 100 %, sans ajustement, puis mesurer le carré.
- `support-mural.blend` et `apercu-support.png` : scène et rendu du STL réel.
- `generate.py`, `requirements.txt` : générateur CAD paramétrique.
- `render.py` : rendu Blender des fichiers exportés.
- `reference-dimensions.json` : provenance du STEP fabricant et cotes extraites.
- `validation.json` : contrôles CAD et STL ; l'ajustement physique n'est pas encore validé.

## Cotes relevées sur le modèle fabricant

Source : [STEP officiel Elecrow `00-irad-21.stp`](https://github.com/Elecrow-RD/CrowPanel-2.1inch-HMI-ESP32-Rotary-Display-480-480-IPS-Round-Touch-Knob-Screen/blob/master/3D%20file/00-irad-21.stp), modèle assemblé, éléments `M3X`. Les empreintes SHA-256 et Git du fichier consulté sont conservées dans `reference-dimensions.json`. Le fichier fabricant n'est pas recopié dans ce dépôt.

Les trois axes forment un triangle équilatéral de **10,3057 mm de côté**, sur un cercle de **11,9 mm de diamètre**. Le modèle présente l'entrée arrière de ces fixations dans le plan STEP Y = −19,5 mm.

Coordonnées des trous sur le support, en mm (X horizontal, Y vertical dans la vue arrière) :

| Trou | X | Y |
|---|---:|---:|
| A | −5,152851 | −2,975 |
| B | +5,152851 | −2,975 |
| C | 0 | +5,950 |

Ce sont les cotes du **fichier fabricant**, pas des mesures de l'exemplaire reçu. Vérifier le gabarit et la révision réelle avant montage définitif.

## Géométrie du support fourni

| Élément | Cote |
|---|---:|
| Encombrement approximatif | 116 × 85,25 × 25 mm |
| Épaisseur de la semelle | 5 mm |
| Hauteur de la jupe au-dessus de la semelle | 20 mm |
| Diamètre intérieur / extérieur de la jupe | 80,2 / 86,2 mm |
| Épaisseur de la jupe | 3 mm |
| Garde axiale avant la couronne rotative (CAD, au repos) | 5,9 mm |
| Hauteur des trois plots au-dessus de la semelle | 8 mm |
| Diamètre extérieur des plots | 9,2 mm |
| Passage des trois vis M3 | Ø 3,4 mm |
| Logement arrière de leur tête | Ø 6,4 mm, profondeur 10 mm |
| Matière sous tête, jusqu'à la face d'appui | 3 mm |
| Entraxe des vis murales | 100 mm |
| Passage des vis murales | Ø 4,5 mm |
| Lamage des têtes murales | Ø 9 mm, profondeur 2,5 mm |
| Sortie basse des câbles | 18 mm de largeur |

Les logements profonds permettent d'utiliser des vis M3 courtes : leur tête est située à seulement 3 mm de la face qui touche le point de fixation de l'écran. **Une M3×6 à tête cylindrique donnerait nominalement 3 mm de prise dans le dispositif.** Vérifier sa longueur sous tête et la profondeur réellement utilisable du taraudage ; ne pas forcer une vis en butée. Une clé hexagonale assez longue permet d'accéder aux têtes par l'arrière avant la pose au mur. Les vis ne sont pas incluses dans les STL.

## Assemblage

1. Imprimer le petit gabarit et présenter les trois passages sur les fixations arrière, sans forcer ni visser une vis trop longue à travers ce gabarit de seulement 2 mm.
2. Imprimer la platine semelle à plat, plots vers le haut. PETG, couches de 0,2 mm, 4 périmètres et environ 30 % de remplissage sont un point de départ à valider avec l'imprimante. Les logements de tête se réduisent vers le haut : contrôler le pontage et le nettoyage des trois alésages profonds.
3. Faire passer les trois vis M3 par le **côté mur**. Poser les plots sur les trois points fixes arrière et serrer modérément. Ne pas prendre appui sur le PCB ou sur les composants.
4. Acheminer USB et sonde dans les ouvertures ; vérifier le dégagement des fiches et leur rayon de courbure.
5. Fixer l'ensemble au mur avec deux vis Ø 4 mm à tête compatible avec le lamage Ø 9 mm et des chevilles adaptées. Les oreilles restent à l'extérieur du diamètre de l'écran, accessibles au tournevis.
6. Vérifier que la molette tourne librement, que la pression complète revient normalement et que les commandes/prises arrière restent accessibles selon l'orientation choisie.

La sonde doit rester à distance de l'air chaud de l'électronique. Cette pièce porte l'écran alimenté en USB 5 V ; elle n'est pas un boîtier pour le Shelly ou du câblage secteur.

## Régénération

Créer un environnement Python séparé, puis :

```sh
python3 -m venv /tmp/thermostat-cad
/tmp/thermostat-cad/bin/pip install -r hardware/enclosure/wall-mount/requirements.txt
/tmp/thermostat-cad/bin/python hardware/enclosure/wall-mount/generate.py --standoff 8 --skirt-height 20
```

`--out /tmp/thermostat-support` permet de conserver les exports fournis. Le paramètre `--standoff` ajuste le dégagement derrière l'écran ; les trois entraxes restent ceux du fabricant. `--skirt-height` ajuste la jupe entre 20 et 24 mm ; le générateur impose aussi une garde axiale théorique de 1,5 mm minimum avant la couronne. L’aperçu fourni et les vérifications concernent la configuration par défaut : plots de 8 mm et jupe de 20 mm. La course réelle du bouton doit toujours être vérifiée.

Pour refaire l'aperçu après génération dans le dossier du projet :

```sh
/Applications/Blender.app/Contents/MacOS/Blender --background \
  --python hardware/enclosure/wall-mount/render.py
```

## Ce qui a été vérifié

- Solides CAD valides, volumes positifs ; support principal en un seul solide connecté.
- STL fermés après export, chaque arête appartenant à deux triangles, volume cohérent avec le CAD.
- Positions des trois axes relevées dans l'assemblage STEP, avec transformations appliquées, et non estimées depuis une photo.
- Contrôle conservateur des enveloppes des 176 solides fabricant : aucun composant ne pénètre les enveloppes des trois plots sous leur plan d'appui, hors contact coplanaire voulu ; les éléments bas du support gardent au moins environ **6,48 mm** de dégagement par rapport au modèle nu. Ce contrôle par enveloppes ne remplace pas un essai d'assemblage.
- Jupe pleine avant ouverture des passages : intersection CAD de volume nul avec le boîtier fixe du STEP fabricant. Les autres composants compris dans sa hauteur sont inclus dans le rayon libre de la jupe, par contrôle conservateur de leurs enveloppes. La couronne rotative commence 5,9 mm au-dessus du bord de la jupe dans le modèle au repos.
- Rendu visuel inspecté.

**Restent à vérifier physiquement :** correspondance avec la carte reçue, profondeur de vis utilisable, tolérances d'impression, tenue mécanique, passage des fiches et câbles réels. Il ne faut pas déduire une validation d'impression ou de résistance du seul contrôle CAD.
