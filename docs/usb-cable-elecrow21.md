# Câble USB de l’Elecrow DHE03921D

La [notice Elecrow](https://www.elecrow.com/download/product/DHE38128D/User_Manual%28Rotary_Display%29.pdf) indique un câble **USB vers MX1.25** de 50 cm. Le connecteur USB IN comporte quatre signaux : VCC, D−, D+ et GND.

Le câble Amazon **B0FBS3WSX4** commandé est un PH2.0 quatre contacts : son pas de 2 mm explique la fiche trop grosse. Le remplacement recherché est **USB-A mâle vers MX1.25 quatre contacts au pas de 1,25 mm**, avec alimentation et données.

Une annonce avec le bon pas ne garantit pas l’ordre des fils : certains vendeurs proposent des variantes « regular » et « reverse ». Faire confirmer le brochage pour le DHE03921D avant achat, ou commander le câble d’origine auprès d’Elecrow. Une référence Amazon compatible n’a pas encore été confirmée.

## Réaliser un câble

Le câble PH2.0 existant peut fournir la partie USB ; remplacer sa petite fiche par un cordon MX1.25 quatre contacts de la bonne forme. Travailler câble débranché des deux côtés et isoler chaque raccord.

| Contact USB-A | Signal à relier au repère de la carte |
|---|---|
| 1 | VCC, +5 V |
| 2 | D− |
| 3 | D+ |
| 4 | GND |

Identifier les contacts USB par leur numérotation et un test de continuité. Suivre les repères/schéma de la carte pour la petite fiche ; ce tableau ne décrit pas l’ordre physique de ses broches. Les couleurs habituelles rouge/blanc/vert/noir ne remplacent pas cette vérification. Vérifier également l’absence de court-circuit entre VCC et GND avant de brancher l’écran.

Il faut un câble USB de données à quatre fils, sans convertisseur USB/UART : le connecteur UART de l’écran est distinct de USB IN.
