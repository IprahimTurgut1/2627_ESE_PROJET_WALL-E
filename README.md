# Wall-E : robot Garbage Collector

Projet de 3e année, spécialité ESE, ENSEA, année 2026-2027. Équipe de 5 étudiants.

Ce dépôt rassemble tout ce que nous avons produit pour notre robot : la carte électronique conçue sous KiCad, le firmware développé sous STM32CubeIDE avec FreeRTOS, et la documentation. Ce README retrace notre démarche, de la conception de la carte jusqu'à sa validation, puis l'architecture logicielle que nous avons choisie.

## Sommaire

1. [Le projet](#1-le-projet)
2. [Architecture matérielle](#2-architecture-matérielle)
3. [Conception du PCB](#3-conception-du-pcb)
4. [Bring-up du PCB](#4-bring-up-du-pcb)
5. [Architecture logicielle](#5-architecture-logicielle)
6. [Prochaines étapes](#6-prochaines-étapes)

---

## 1. Le projet

### Objectif

Notre robot évolue sur une table sans bordure où sont posées des canettes de plusieurs couleurs. Il doit ramasser les canettes **rouges** et **bleues** et les ramener chacune dans la zone de sa couleur. Les canettes des autres couleurs sont des obstacles : le robot les laisse en place et les contourne. Le sujet fixe plusieurs niveaux de difficulté :

| Niveau | Ce que le robot doit savoir faire |
| --- | --- |
| 0 | Se déplacer sans tomber de la table |
| 1 | Détecter une canette, aller vers elle et lire sa couleur |
| 2 | Ramener les canettes rouges et bleues dans leur zone, en évitant les autres canettes |
| 3 | Se localiser sur la table |

### Le principe mécanique : une barrière plutôt qu'une pince

Nous avons choisi de ne pas saisir les canettes avec une pince. L'avant du robot forme un logement en U, assez large pour recevoir une canette. Une barrière, actionnée par le servomoteur, peut fermer ce logement.

Pour ramasser une canette, le robot avance vers elle jusqu'à ce qu'elle entre dans le U. Le capteur de couleur, placé au fond du logement, détecte sa présence et lit sa couleur :
- si elle est **rouge ou bleue**, le servomoteur ferme la barrière et la canette est emprisonnée. Le robot l'emmène dans la zone de sa couleur, ouvre la barrière et recule : la canette reste sur place ;
- si elle est **d'une autre couleur**, le robot recule sans fermer la barrière, tourne et reprend sa recherche.

Ce principe nous a paru plus simple et plus fiable qu'une pince. Le servomoteur n'a que deux positions (barrière ouverte ou fermée) et il n'a pas besoin de serrer la canette : c'est le U qui la guide pendant les déplacements. Le même capteur sert à la fois à détecter la canette, par sa mesure de proximité, et à lire sa couleur.

![Modèle 3D du robot, vue de côté](readme_et_images/documentation/images/robot_3d_vue_laterale.jpg)

![Modèle 3D du robot, vue de dessus : logement en U et barrière](readme_et_images/documentation/images/robot_3d_vue_dessus.jpg)

### Calendrier

| Période | Ce que nous faisons |
| --- | --- |
| Jusqu'à la Toussaint | Électronique : schéma, BOM, placement, routage, commande du PCB |
| De la Toussaint à Noël | Mise en route de la carte, drivers, architecture du code, FreeRTOS ; revue de code et soutenance avant le 19 décembre |
| Après Noël | Stratégie et comportements du robot ; challenge le vendredi 15 janvier 2027 |

### Organisation du dépôt

```
hardware/          schémas, PCB, BOM et fichiers de fabrication (KiCad)
software/          firmware STM32 (CubeIDE, FreeRTOS)
documentation/     datasheets, notes
readme_et_images/  copie du README et images (documentation/images/)
```

---

## 2. Architecture matérielle

Nous avons construit la carte autour d'un STM32G431RBT6. L'énergie vient d'une batterie Li-ion 1S, gérée par un chargeur BQ25896 et suivie par une jauge BQ27220. Les capteurs (deux capteurs de distance et un capteur de couleur) sont sur des modules externes, reliés à la carte par des connecteurs.

![Schéma bloc de la carte](readme_et_images/documentation/images/schema_bloc.jpg)

### Composants principaux

| Fonction | Composant | Bus ou broches |
| --- | --- | --- |
| Microcontrôleur | STM32G431RBT6 (LQFP-64), quartz 16 MHz Y301 | |
| Chargeur et boost OTG | BQ25896 (U204) | I2C1 |
| Jauge de batterie | BQ27220 (U202), shunt 10 mΩ R218 | I2C1 |
| Régulateur 3,3 V | AP2112K-3.3 (U201) | VSYS vers +3.3V |
| Pont en H moteurs | DRV8833 (U401), shunts 200 mΩ R401 et R402 | TIM8, nSLEEP, nFAULT |
| Capteurs de distance | 2 x VL53L0X sur modules externes | I2C2, XSHUT, GPIO1 |
| Capteur de couleur et de proximité | APDS-9960 sur module externe, au fond du logement en U | I2C2, INT |
| Barrière | Servomoteur | PWM TIM4 |
| LED RGB | Anneau NeoPixel sur J503, adaptateur de niveau SN74AHCT1G125 (U501) | PB14 |
| Protection USB | USBLC6-2SC6 (U203) | |
| Programmation | Connecteur STDC14 (J301) | SWD, SWO, NRST, VCP |

### Brochage du microcontrôleur

| Broche | Signal | Usage |
| --- | --- | --- |
| PA0, PA1 | ENCA_BOUT, ENCB_BOUT | Codeur du moteur B (TIM2) |
| PA2, PA3 | VCP_TX, VCP_RX | LPUART1 vers le ST-LINK (115200 bauds) |
| PA5 | LED_STATUS | LED STATUS D302 |
| PA6, PA7 | ENCA_AOUT, ENCB_AOUT | Codeur du moteur A (TIM3) |
| PA8, PA9 | SDA_CAPT, SCL_CAPT | I2C2, capteurs |
| PA11, PA12 | USB_DM, USB_DP | USB (non utilisé pour l'instant) |
| PA13, PA14, PB3 | SWDIO, SWCLK, SWO | Debug |
| PA15, PB7 | SCL, SDA | I2C1, énergie |
| PB0 | APDS_INT | Interruption du capteur de couleur |
| PB1, PB2 | TOF_L_GPIO1, TOF_L_XSHUT | ToF gauche |
| PB5 | GAUGE_INT | Interruption de la jauge |
| PB6 | SERVO_PWM | Servomoteur de la barrière (TIM4_CH1) |
| PB8 | BOOT0 | Tiré à la masse par R301 |
| PB10 | CHG_INT | Interruption du chargeur |
| PB12 | CHG_OTG | Activation du boost OTG |
| PB13 | TOF_R_GPIO1 | ToF droit |
| PB14 | NEOPIXEL | Donnée NeoPixel |
| PB15 | CHG_PG | Power Good du chargeur (actif bas) |
| PC5 | TOF_R_XSHUT | ToF droit |
| PC6 à PC9 | MOT_AIN1, AIN2, BIN1, BIN2 | PWM des moteurs (TIM8_CH1 à CH4) |
| PC10 | MOT_nSLEEP | Activation du DRV8833 |
| PC11 | MOT_nFAULT | Défaut du DRV8833 (actif bas) |
| PF0, PF1 | OSC_IN, OSC_OUT | Quartz 16 MHz |

### Connecteurs

| Repère | Nom en sérigraphie | Broches |
| --- | --- | --- |
| J201 | USB-C | Alimentation et données USB |
| J202 | Batterie | 1 : PACK+ (via le fusible F201), 2 : GND |
| J301 | STDC14 | 3 : 3V3 (mesure), 4 : SWDIO, 6 : SWCLK, 8 : SWO, 12 : NRST, 13 : VCP_RX, 14 : VCP_TX |
| J302 | SERVO | 1 : PWM, 2 : +5V_USB, 3 : GND |
| J401 | ENCODEUR_A | 1 : moteur +, 2 : 3V3, 3 : codeur A, 4 : codeur B, 5 : GND, 6 : moteur - |
| J402 | ENCODEUR_B | Même brochage que J401 |
| J501 | TOF_GAUCHE | 1 : 3V3, 2 : GND, 3 : SCL, 4 : SDA, 5 : GPIO1, 6 : XSHUT |
| J502 | TOF_DROIT | Même brochage que J501 |
| J503 | NEOPIXEL | 1 : VBUS, 2 : données (DOUT de D501), 3 : GND |
| J504 | COULEUR | 1 : 3V3, 2 : non connecté, 3 : GND, 4 : SCL, 5 : SDA, 6 : INT |

### Alimentation

![Arbre d'alimentation](readme_et_images/documentation/images/arbre_alimentation.jpg)

Quand l'USB est branché, le rail +5V_USB vient directement du VBUS, à travers une diode idéale (Q202, Q203). Sur batterie, c'est le boost OTG du BQ25896 qui le fournit. La broche CHG_OTG est tirée à VSYS par R206, et Q201 la force à 0 dès que le VBUS est présent, pour que le boost ne démarre jamais quand l'USB est branché. Le 3,3 V du microcontrôleur et des capteurs est produit par le LDO AP2112K à partir de VSYS.

---

## 3. Conception du PCB

### Schéma

Nous avons découpé le schéma en quatre feuilles, une par fonction :
- `alim.kicad_sch` : USB-C, chargeur, jauge, LDO et diode idéale ;
- `mcu.kicad_sch` : microcontrôleur, quartz, connecteur de debug, LED ;
- `moteur.kicad_sch` : DRV8833 et connecteurs des moteurs ;
- `capteur.kicad_sch` : connecteurs des capteurs I2C2 et sortie NeoPixel.

Les symboles et empreintes que nous avons créés pour le projet sont rangés dans `wall_e.kicad_sym`.

### Carte

| Caractéristique | Valeur |
| --- | --- |
| Dimensions | 100 x 40 mm |
| Couches | 4 : F.Cu signaux, In1.Cu plan de masse, In2.Cu plan +3.3V, B.Cu signaux |
| Pistes de puissance | 0,8 mm (VBUS, VSYS, +5V_USB, BAT, sorties moteurs), 0,5 mm là où la place manque |
| Pistes de signal | 0,2 à 0,3 mm |
| Vias | 0,6 / 0,3 mm (signal), 0,8 / 0,4 mm (puissance) |
| Fabrication | JLCPCB, avec assemblage des composants CMS |

Nous avons choisi quatre couches pour avoir un plan de masse continu sous toute la carte et un plan 3,3 V dédié : chaque composant se raccorde aux deux plans par un via court, ce qui libère les couches externes pour les signaux.

### Placement

Nous avons placé les composants par fonction :
- **Bord gauche** : la chaîne d'énergie (connecteur batterie, BQ25896, inductance L201, BQ27220 et son shunt), au plus près du connecteur batterie pour garder des pistes de puissance courtes.
- **Centre** : le microcontrôleur, son quartz collé aux broches PF0/PF1 et le connecteur STDC14. Les points de test sont alignés sous le microcontrôleur, chacun avec son nom en sérigraphie.
- **Droite** : le DRV8833 et son condensateur de découplage C404 (470 µF), et l'USB-C en bord de carte.
- **Bords haut et bas** : tous les connecteurs vers l'extérieur (capteurs, NeoPixel, servomoteur, codeurs), pour câbler le robot sans faire passer de fils au-dessus de la carte.

### Routage et carte assemblée

![Routage du PCB : couches de cuivre externes](readme_et_images/documentation/images/pcb_routage.png)

Les couches internes ne sont pas représentées : In1.Cu est un plan de masse plein et In2.Cu un plan +3.3V plein.

![Carte assemblée par JLCPCB, à sa réception](readme_et_images/documentation/images/pcb_carte_assemblee.jpg)

### Préparation de la commande

Avant la commande, notre professeur a relu nos fichiers de fabrication. Voici ses remarques et ce que nous avons corrigé :

| Remarque | Ce que nous avons fait |
| --- | --- |
| Beaucoup de composants mal orientés dans l'aperçu 3D de JLCPCB | Nous avons corrigé les rotations dans le fichier de placement (CPL) pour aligner le point violet sur la broche 1 : +270° pour les boîtiers LQFP, WQFN et HTSSOP, +180° pour les SOT-23, SOT-363, SOT-523, le condensateur chimique et le connecteur JST |
| Jauge BQ27220 tournée et légèrement décalée | Nous avons ajusté sa rotation et sa position à la main dans l'aperçu JLCPCB |
| USB-C J201 et shunt R402 absents du fichier de placement | Nous les avons ajoutés, et décoché l'option « exclure des fichiers de position » de R402 |
| Connecteur batterie nommé ALIM sur le PCB et J202 dans la BOM | Nous avons aligné les désignateurs entre la BOM et le CPL |
| Composants indisponibles | Nous avons remplacé le 2SK3019 par un 2N7002T (C40106), le MMDT5401 par un MMDT3906 (C20534) et le shunt 10 mΩ 0805 par un CUM080515FR010 (C5185583), avec les mêmes boîtiers pour ne pas reprendre le routage |
| LED WS2812B (D501) en rupture de stock | Sur conseil du professeur, nous l'avons laissée non montée et l'avons remplacée par un pont de soudure entre ses pastilles DIN et DOUT (voir le test 3) |

Les résistances de tirage de l'I2C2 (R501, R502) ne sont volontairement pas montées : les modules capteurs ont déjà les leurs.

---

## 4. Bring-up du PCB

À la réception des cartes, nous les avons validées pas à pas, en partant de l'alimentation pour finir par chaque périphérique, testé indépendamment des autres. Pour chaque test, nous décrivons notre démarche, ce qui le rend réussi ou échoué, et ce que nous avons observé. En suivant ces étapes dans l'ordre, n'importe qui ayant reçu notre carte peut la valider seul.

### Matériel utilisé

- Multimètre (continuité et tension)
- Alimentation de laboratoire avec limitation de courant, ou port USB d'un PC
- ST-LINK V3 avec nappe STDC14
- STM32CubeIDE et STM32CubeProgrammer
- Terminal série à 115200 bauds (celui de CubeIDE ou Tera Term)
- Batterie Li-ion 1S, modules VL53L0X et APDS-9960, moteurs avec codeurs, servomoteur, anneau NeoPixel
- Oscilloscope, pour le quartz, les PWM et la NeoPixel

### Récapitulatif

| N° | Test | Résultat |
| --- | --- | --- |
| 1 | Inspection visuelle | Réussi |
| 2 | Absence de court-circuit | Réussi |
| 3 | Pont de soudure de D501 | Réussi |
| 4 | Première mise sous tension et rails | Réussi |
| 5 | Connexion SWD | Réussi |
| 6 | LED STATUS | Réussi |
| 7 | Quartz HSE | Réussi |
| 8 | Liaison série (VCP) | Réussi |
| 9 | Bus I2C1 : chargeur et jauge | Réussi |
| 10 | Batterie, charge et OTG | Réussi |
| 11 | Bus I2C2 : ToF gauche et droit | Réussi |
| 12 | Capteur de couleur | Réussi |
| 13 | Moteurs et DRV8833 | Réussi |
| 14 | Codeurs | Réussi |
| 15 | Servomoteur de la barrière | Réussi |
| 16 | NeoPixel | Réussi |

### Test 1 : inspection visuelle

- **Démarche** : nous avons examiné la carte à la loupe : sens de la broche 1 de chaque circuit intégré, absence de pont entre les broches fines (LQFP-64 du microcontrôleur, HTSSOP-16 du DRV8833), orientation des composants polarisés (LED, C404, quartz Y301) et propreté de la carte.
- **Réussi si** : aucune soudure manquante, aucun pont, aucun corps étranger ; chaque repère de broche 1 correspond à la sérigraphie.
- **Échoué si** : un composant est absent, mal tourné, ou un pont de soudure est visible.
- **Ce que nous avons observé** : la carte est conforme. Nous avons seulement trouvé quelques fibres fines autour de J301 et du connecteur TOF_DROIT, que nous avons retirées à la brosse avant la mise sous tension. L'emplacement de D501 est vide, comme prévu (voir le test 3).

### Test 2 : absence de court-circuit

- **Démarche** : carte non alimentée, nous avons vérifié au multimètre, en mode continuité, chaque rail par rapport à la masse (TP201) : TP205 (VBUS), TP202 (VSYS), TP204 (+5V_USB), TP206 (BAT) et TP203 (+3.3V).
- **Réussi si** : aucun rail ne sonne. Un bip très bref au début est normal, c'est la charge des condensateurs.
- **Échoué si** : bip continu. Il ne faut alors pas alimenter la carte, mais chercher le court-circuit autour des composants du rail concerné.
- **Ce que nous avons observé** : aucun court-circuit.

### Test 3 : pont de soudure de D501

La carte prévoyait une LED WS2812B-Mini (D501) en tête de la chaîne NeoPixel : le signal sort de l'adaptateur de niveau U501, entre dans D501 par DIN, et ressort par DOUT vers le connecteur J503, où se branche l'anneau NeoPixel. Cette LED n'était pas en stock chez JLCPCB. Le professeur nous a demandé de la laisser non montée et de relier directement ses pastilles DIN et DOUT, pour que le signal passe tout droit de U501 à l'anneau.

- **Démarche** : nous avons relié la pastille 4 (DIN) et la pastille 2 (DOUT) de l'empreinte de D501 par un pont de soudure. Les deux pastilles sont en diagonale sur l'empreinte : le pont passe donc entre les deux autres pastilles, sans les toucher. Ces deux pastilles sont la 1 (+5V_USB) et la 3 (GND). Nous avons ensuite contrôlé le pont au multimètre.
- **Réussi si** : continuité entre DIN et DOUT, et aucune continuité entre le pont et les pastilles 1 (+5V_USB) et 3 (GND).
- **Échoué si** : pas de continuité entre DIN et DOUT, ou court-circuit avec +5V_USB ou GND.
- **Ce que nous avons observé** : le pont est continu et isolé des deux autres pastilles. La NeoPixel a ensuite fonctionné (test 16).

### Test 4 : première mise sous tension et rails

- **Démarche** :
  1. Sans batterie ni périphérique, nous avons alimenté la carte par l'USB-C, avec une alimentation limitée à 200 mA.
  2. Nous avons vérifié que la LED POWER (D301) s'allumait.
  3. Nous avons mesuré chaque rail par rapport à TP201 (GND).
  4. Nous avons vérifié au toucher que rien ne chauffait (U201, U204, U301, U401).
- **Réussi si** : la LED POWER est allumée, aucun composant ne chauffe, et les rails ont les valeurs suivantes :

  | Point de test | Valeur attendue |
  | --- | --- |
  | TP205 VBUS | 5,0 V ± 0,25 V |
  | TP204 +5V_USB | environ 5 V (VBUS moins la chute de Q203) |
  | TP202 VSYS | 3,5 à 5 V |
  | TP203 +3.3V | 3,3 V ± 0,1 V |
  | Courant total | quelques dizaines de mA |

- **Échoué si** : un rail est absent ou hors tolérance, l'alimentation passe en limitation de courant, ou un composant chauffe. Il faut alors couper tout de suite.
- **Ce que nous avons observé** : la LED POWER s'allume, tous les rails sont dans les tolérances et aucun composant ne chauffe.

### Test 5 : connexion SWD

- **Démarche** : carte alimentée par l'USB-C, nous avons branché le ST-LINK sur J301, détrompeur de la nappe côté broche 1. Dans STM32CubeProgrammer, nous avons choisi l'interface ST-LINK, le mode Normal, puis cliqué sur Connect.
- **Réussi si** : le microcontrôleur est reconnu (STM32G43x/G44x, Device ID 0x468) avec une tension cible d'environ 3,3 V.
- **Échoué si** : « No target found » ou tension cible à 0 V. Il faut alors vérifier le sens de la nappe, le 3,3 V sur la broche 3 de J301 et les soudures de PA13 et PA14.
- **Ce que nous avons observé** : le microcontrôleur est reconnu du premier coup.

### Test 6 : LED STATUS

- **Démarche** : nous avons écrit un programme minimal, sur l'oscillateur interne (HSI), avec PA5 configurée en sortie et une boucle `HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5); HAL_Delay(500);`.
- **Réussi si** : D302 clignote à 1 Hz.
- **Échoué si** : la LED reste éteinte alors que la console affiche « Download verified successfully ». Il faut alors mesurer PA5 du côté de R303 : 3,3 V avec la LED éteinte indique une LED montée à l'envers ou mal soudée.
- **Ce que nous avons observé** : la LED clignote à 1 Hz. La première compilation avait échoué à cause d'une faute de frappe dans le nom de la broche (`LED_SATUS_Pin`), vite corrigée.

### Test 7 : quartz HSE

Pour tester le quartz seul, sans que son éventuel échec ne bloque le programme, nous avons laissé CubeMX sur l'oscillateur interne et démarré le quartz nous-mêmes dans le code.

- **Démarche** :
  1. Dans CubeMX : HSE désactivé, horloge système sur le HSI.
  2. Dans le code : démarrage du HSE avec `HAL_RCC_OscConfig`, puis bascule de l'horloge système dessus avec `HAL_RCC_ClockConfig`.
  3. La LED clignote lentement si tout réussit, vite en cas d'échec.
  4. En complément, nous avons sorti le HSE sur la broche MCO (PA8, point de test SDA_CAPT, aucun capteur branché) pour l'observer à l'oscilloscope.
- **Réussi si** : clignotement lent, et un signal à 16 MHz sur PA8.
- **Échoué si** : clignotement rapide. Le quartz ne démarre pas : il faut vérifier l'orientation de Y301 (broches 1 et 3 vers le quartz, 2 et 4 vers la masse) et les soudures de Y301, C310 et C311.
- **Ce que nous avons observé** : le quartz démarre, la LED clignote lentement et le 16 MHz est visible sur PA8.

### Test 8 : liaison série (VCP)

- **Démarche** :
  1. Nous avons réglé l'horloge à 170 MHz : HSE, puis PLL avec M = /4, N = x85, R = /2.
  2. Nous avons configuré LPUART1 sur PA2/PA3 à 115200 bauds.
  3. Nous avons redirigé `printf` vers LPUART1 et affiché la fréquence système (`HAL_RCC_GetSysClockFreq`) une fois par seconde.
  4. Nous avons ouvert le port COM du ST-LINK à 115200 bauds.
- **Réussi si** : le texte est lisible et affiche `SYSCLK = 170000000 Hz`.
- **Échoué si** : caractères illisibles (débit ou horloge faux) ou rien du tout (mauvais port COM).
- **Ce que nous avons observé** : le texte s'affiche correctement à 170 MHz. Nous avions rencontré deux pièges en préparant ce test sur une Nucleo :
  - LPUART1 était grisé dans CubeMX parce que le projet avait été créé depuis le Board Selector. Nous l'avons recréé depuis le MCU Selector.
  - Les caractères étaient illisibles, parce que CubeMX règle LPUART1 à 209700 bauds par défaut. Nous l'avons remis à 115200.

### Test 9 : bus I2C1, chargeur et jauge

- **Démarche** : nous avons balayé les adresses de 0x01 à 0x7F avec `HAL_I2C_IsDeviceReady` sur I2C1 (PA15/PB7), puis lu un registre d'identification de chaque composant.
- **Réussi si** :
  - le BQ25896 répond à l'adresse 0x6B, et son registre REG14 donne le numéro de pièce du BQ25896 ;
  - le BQ27220 répond à l'adresse 0x55, et sa commande Voltage (0x08) renvoie la tension de la batterie en mV.
- **Échoué si** : aucune adresse ne répond. Il faut alors vérifier les résistances de tirage R210 et R212 (1,5 kΩ) et la présence de 3,3 V au repos sur TP207 (SCL) et TP208 (SDA).
- **Ce que nous avons observé** : les deux composants répondent à leur adresse.

### Test 10 : batterie, charge et OTG

- **Démarche** :
  1. Batterie seule : nous avons mesuré BAT (TP206) et VSYS, puis lu la tension et la charge (StateOfCharge) sur la jauge.
  2. USB branché : nous avons vérifié l'allumage de D201 (Power Good) et de la LED de charge D202, et lu le registre d'état REG0B du BQ25896.
  3. USB débranché, batterie branchée : nous avons activé le boost OTG (broche CHG_OTG à 1 et bit OTG_CONFIG de REG03), puis mesuré +5V_USB sur TP204.
  4. Nous relançons le watchdog du BQ25896 (bit WD_RST de REG03) toutes les secondes. Sans cela, il revient à sa configuration par défaut au bout de 40 s.
- **Réussi si** : la tension lue par la jauge correspond à celle mesurée sur BAT, à 50 mV près ; la charge démarre quand l'USB est branché ; +5V_USB vaut environ 5 V sur batterie.
- **Échoué si** : pas de charge, défaut signalé dans REG0C, ou +5V_USB absent sur batterie.
- **Ce que nous avons observé** : la jauge donne la bonne tension, la charge démarre avec l'USB et le boost fournit bien le +5V_USB sur batterie.

### Test 11 : bus I2C2, ToF gauche et droit

Nous avions d'abord validé un VL53L0X seul sur une Nucleo-G431RB, avec des fils Dupont, en utilisant les mêmes broches que la carte (I2C2 sur PA8/PA9). Cela nous a permis d'écrire et de mettre au point notre driver `vl53l0x.c` avant même de recevoir le PCB.

- **Démarche** :
  1. Nous avons branché un module sur TOF_GAUCHE (J501), balayé l'I2C2 (adresse 0x29 attendue), lu le registre d'identification 0xC0 (0xEE attendu), puis affiché la distance en boucle.
  2. Nous avons recommencé avec un module seul sur TOF_DROIT (J502).
  3. Avec les deux modules branchés, les deux capteurs ont la même adresse au démarrage. Nous maintenons le droit en reset (XSHUT sur PC5 à 0), donnons l'adresse 0x30 au gauche (registre 0x8A), puis libérons le droit.
- **Réussi si** : chaque capteur renvoie l'identifiant 0xEE, la distance reste stable à ± 5 mm devant un obstacle fixe, et le balayage trouve 0x29 et 0x30 quand les deux sont branchés.
- **Échoué si** : aucune adresse ne répond (les modules doivent avoir leurs propres tirages, puisque R501 et R502 ne sont pas montées), ou un seul capteur répond quand les deux sont branchés (problème de XSHUT).
- **Ce que nous avons observé** : les deux capteurs répondent ensemble, aux adresses 0x29 et 0x30. Les distances sont stables, à ± 2 mm près.

### Test 12 : capteur de couleur APDS-9960

- **Démarche** : nous avons branché le module sur COULEUR (J504), balayé l'I2C2 (adresse 0x39), lu le registre d'identification 0x92, puis les canaux rouge, vert, bleu et clair devant des cartons de couleur.
- **Réussi si** : l'identifiant vaut 0xAB, et le canal dominant correspond à la couleur présentée.
- **Échoué si** : pas de réponse, ou canaux identiques quelle que soit la couleur.
- **Ce que nous avons observé** : le capteur répond et distingue bien les trois couleurs.

### Test 13 : moteurs et DRV8833

- **Démarche** :
  1. Nous avons branché les deux moteurs sur ENCODEUR_A et ENCODEUR_B.
  2. Nous avons mis nSLEEP (PC10) à 1, puis appliqué une PWM à 20 kHz avec un rapport cyclique de 30 % sur AIN1, AIN2 à 0, puis l'inverse. Même chose pour le moteur B.
  3. Nous avons surveillé nFAULT (TP401) pendant tout le test.
- **Réussi si** : chaque moteur tourne dans les deux sens, sa vitesse suit le rapport cyclique, et nFAULT reste à 1.
- **Échoué si** : un moteur reste immobile, nFAULT passe à 0 (surintensité ou surchauffe), ou +5V_USB chute.
- **Ce que nous avons observé** : les deux moteurs tournent dans les deux sens et suivent le rapport cyclique, sans défaut signalé.

### Test 14 : codeurs

- **Démarche** : nous avons configuré TIM3 (PA6/PA7) et TIM2 (PA0/PA1) en mode codeur, tourné chaque roue d'un tour à la main et affiché le compteur.
- **Réussi si** : le compteur augmente dans un sens et diminue dans l'autre, et un tour de roue donne toujours le même nombre d'impulsions.
- **Échoué si** : le compteur reste figé, ou ne change que dans un sens (une seule voie reçue).
- **Ce que nous avons observé** : les deux codeurs comptent dans les deux sens, de façon reproductible. Ce nombre d'impulsions par tour servira à l'odométrie.

### Test 15 : servomoteur de la barrière

- **Démarche** : nous avons généré sur TIM4_CH1 (PB6) un signal à 50 Hz, avec des impulsions de 1 ms, puis 1,5 ms, puis 2 ms.
- **Réussi si** : le servomoteur prend trois positions distinctes et stables, sans chute de +5V_USB.
- **Échoué si** : pas de mouvement, ou servomoteur qui tremble.
- **Ce que nous avons observé** : le servomoteur prend les trois positions, sans tremblement.

### Test 16 : NeoPixel

- **Démarche** : avec l'anneau NeoPixel branché sur J503, nous avons envoyé les couleurs rouge, vert et bleu sur PB14 grâce au driver `neopixel.c` du TD. À l'oscilloscope, nous avons vérifié que le signal passait de 3,3 V en sortie du microcontrôleur à 5 V en sortie de U501.
- **Réussi si** : l'anneau affiche les trois couleurs dans l'ordre.
- **Échoué si** : l'anneau reste éteint (pont de D501 ou alimentation de J503 à vérifier) ou affiche de mauvaises couleurs (ordre GRB ou timings).
- **Ce que nous avons observé** : l'anneau affiche les trois couleurs, ce qui valide aussi le pont de soudure de D501.

---

## 5. Architecture logicielle

### Principe

Avant d'intégrer les codes de chaque composant, nous avons posé l'architecture du firmware. Nous avons repris le modèle des TD FreeRTOS (`td4_complete`), qui repose sur deux idées :
- **un objet actif** : une file d'événements privée, une tâche et une machine à états. Il traite chaque événement jusqu'au bout, sans jamais attendre (run-to-completion) ;
- **des tâches BSP** : tout ce qui doit attendre un périphérique lent est fait dans une tâche dédiée, qui envoie ensuite un événement à l'objet actif. Dans le TD4, `bsp_task` lit les boutons et la tâche `DISPLAY` envoie l'image à l'écran I2C.

Le code est rangé en trois couches :

| Couche | Rôle | Dépend de |
| --- | --- | --- |
| `Drivers/` | Pilote de chaque composant (registres, séquences d'initialisation) | rien d'autre que le bus qu'on lui fournit |
| `bsp/` | Lien avec la HAL : broches, timers, bus I2C, tâches d'acquisition | HAL, FreeRTOS, drivers |
| `app/` | Objet actif, machine à états, asservissement des moteurs | BSP, FreeRTOS |

![Architecture en couches](readme_et_images/documentation/images/architecture_couches.jpg)

### Une tâche par périphérique lent

Une mesure VL53L0X dure environ 33 ms, et une transaction I2C en polling quelques millisecondes : notre objet actif ne doit jamais les attendre. Nous avons donc découpé la BSP en plusieurs modules, avec une tâche pour chaque périphérique lent :

| Module | Tâche | Rôle |
| --- | --- | --- |
| `bsp` | non | LED, servomoteur de la barrière, PWM des moteurs, codeurs, temps : accès directs aux registres, sans attente |
| `bsp_i2c` | non | Un mutex par bus I2C |
| `bsp_tof` | oui, toutes les 50 ms | Lit les deux VL53L0X et envoie `EVT_TOF` |
| `bsp_color` | oui, à la demande | Surveille la proximité au fond du U (`EVT_CAN_INSIDE`), puis lit la couleur (`EVT_COLOR`) |
| `bsp_power` | oui, toutes les secondes ou sur CHG_INT | Watchdog du chargeur, jauge, détection USB ; envoie `EVT_BATTERY` et `EVT_USB` |

Nous avons choisi une tâche par type de capteur, et non une par capteur. Les deux ToF sont sur le même bus et seraient de toute façon lus l'un après l'autre : deux tâches n'apporteraient rien et consommeraient de la mémoire. La couleur et l'énergie ont en revanche des rythmes différents, donc chacune a sa tâche.

L'I2C2 est partagé par trois capteurs et deux tâches (`bsp_tof` et `bsp_color`). Chaque transaction se fait donc entre `bsp_i2c_lock()` et `bsp_i2c_unlock()`, avec un mutex FreeRTOS qui gère aussi l'héritage de priorité.

### Tâches et priorités

| Tâche | Priorité | Période | Bloque sur |
| --- | --- | --- | --- |
| `MOTION` | 5 | 10 ms | `vTaskDelayUntil` |
| `TOF` | 4 | 50 ms | `vTaskDelayUntil`, mutex I2C2 |
| Timers FreeRTOS | 4 | | file de commandes |
| `COLOR` | 3 | 50 ms en surveillance, sinon à la demande | notification |
| `APP` | 2 | événements | sa file |
| `POWER` | 1 | 1 s | notification avec délai, mutex I2C1 |
| `SHELL` | 1 | | UART |

Comme dans le TD4, nous avons donné les priorités les plus hautes aux tâches courtes qui bloquent souvent. `MOTION` passe devant toutes les autres, parce que l'asservissement des moteurs doit tourner à une période fixe.

![Tâches et échanges d'événements](readme_et_images/documentation/images/taches_evenements.jpg)

### Événements

| Événement | Émis par | Donnée |
| --- | --- | --- |
| `EVT_START` | shell (commande `start`) | |
| `EVT_TOF` | `bsp_tof` | côté (gauche ou droit) et distance en mm |
| `EVT_CAN_SEEN` | d1=d2 | canette repérée devant le robot |
| `EVT_OBSTACLE` | Capteurs couleurs | canette d'une autre couleur devant le robot pendant le transport |
| `EVT_CAN_INSIDE` | `bsp_color` (proximité) | canette entrée dans le U |
| `EVT_COLOR` | `bsp_color` | rouge, bleu, autre ou inconnue |
| `EVT_MOVE_DONE` | `motion` | déplacement terminé |
| `EVT_TIMER` | timers logiciels | fin de temporisation (barrière, timeout) |
| `EVT_BATTERY` | `bsp_power` | charge en % |
| `EVT_USB` | `bsp_power` | USB branché ou débranché |
| `EVT_FAULT` | interruption nFAULT, chargeur | origine du défaut |

### Machine à états du robot

La machine à états suit le principe de la barrière : le robot fait entrer la canette dans le U, lit sa couleur, puis la garde ou la laisse.

![Machine à états du robot](readme_et_images/documentation/images/machine_etats.jpg)

| État | Ce que fait le robot en entrant | Événement | État suivant |
| --- | --- | --- | --- |
| INIT | Ouvre la barrière, arrête les moteurs | | ATTENTE |
| ATTENTE | Allume la LED STATUS | `EVT_START` | RECHERCHE |
| RECHERCHE | Barrière ouverte, tourne sur place | `EVT_CAN_SEEN` | APPROCHE |
| APPROCHE | Avance vers la canette, surveille la proximité au fond du U | `EVT_CAN_INSIDE` / timeout de 8 s | IDENTIFICATION / RECHERCHE |
| IDENTIFICATION | S'arrête, lit la couleur, barrière encore ouverte | `EVT_COLOR` rouge ou bleu / autre couleur ou timeout | CAPTURE / REJET |
| CAPTURE | Ferme la barrière | fin de la temporisation (0,5 s) | TRANSPORT |
| TRANSPORT | Se dirige vers la zone de la couleur | `EVT_MOVE_DONE` | LIBERATION |
| LIBERATION | S'arrête, ouvre la barrière | fin de la temporisation (0,5 s) | RECUL |
| RECUL | Recule de 150 mm, la canette reste dans la zone | `EVT_MOVE_DONE` | RECHERCHE |
| REJET | Recule de 150 mm, puis tourne de 120° | `EVT_MOVE_DONE` (deux fois) | RECHERCHE |
| EVITEMENT | Recule de 150 mm, puis tourne de 120° | `EVT_MOVE_DONE` (deux fois) | état interrompu |
| BATTERIE_FAIBLE | Coupe les moteurs, ouvre la barrière | `EVT_USB` | ATTENTE |
| ERREUR | Coupe les moteurs | reset | INIT |

Trois situations interrompent la mission :
- le **bord de la table** (`EVT_TOF`), pendant RECHERCHE, APPROCHE, TRANSPORT ou RECUL, et une **canette d'une autre couleur** devant le robot pendant le TRANSPORT (`EVT_OBSTACLE`) : passage en EVITEMENT, puis retour à l'état interrompu. Si le robot transportait une canette, la barrière reste fermée ;
- une **batterie sous 15 %** (`EVT_BATTERY`), depuis n'importe quel état : passage en BATTERIE_FAIBLE ;
- un **défaut** du pont en H ou du chargeur (`EVT_FAULT`), depuis n'importe quel état : passage en ERREUR.

Cette machine à états suit les niveaux du sujet : INIT, ATTENTE, RECHERCHE, EVITEMENT et ERREUR suffisent pour le niveau 0 ; APPROCHE, IDENTIFICATION et REJET s'ajoutent pour le niveau 1 ; CAPTURE, TRANSPORT, LIBERATION et RECUL pour le niveau 2.

![Séquence de capture d'une canette rouge](readme_et_images/documentation/images/sequence_capture.jpg)

### Structure du code

```
software/
├── Core/
│   ├── Inc/                      en-têtes générés par CubeMX (main.h, FreeRTOSConfig.h...)
│   └── Src/
│       └── main.c                initialisations CubeMX, création des tâches, démarrage de FreeRTOS
├── Drivers/
│   ├── STM32G4xx_HAL_Driver/     HAL de ST
│   ├── CMSIS/
│   ├── drv_vl53l0x/              capteur de distance (validé sur Nucleo puis sur la carte)
│   ├── drv_apds9960/             capteur de couleur et de proximité
│   ├── drv_bq25896/              chargeur
│   ├── drv_bq27220/              jauge de batterie
│   └── drv_neopixel/             anneau NeoPixel (repris du TD)
├── bsp/
│   ├── bsp.c / bsp.h             LED, servomoteur, moteurs, codeurs, interruptions EXTI
│   ├── bsp_i2c.c / bsp_i2c.h     mutex des deux bus I2C
│   ├── bsp_tof.c / bsp_tof.h     tâche TOF : deux VL53L0X, changement d'adresse par XSHUT
│   ├── bsp_color.c / bsp_color.h tâche COLOR : proximité au fond du U, lecture de la couleur
│   └── bsp_power.c / bsp_power.h tâche POWER : watchdog du chargeur, jauge, USB
└── app/
    ├── events.h                  types d'événements
    ├── app.c / app.h             objet actif : file privée, tâche APP, app_post_event
    ├── strategy.c / strategy.h   machine à états du robot
    ├── app_timers.c / app_timers.h  timers logiciels (repris du TD4)
    └── motion.c / motion.h       tâche MOTION : asservissement des deux moteurs à 10 ms
```

Chaque module expose peu de fonctions, et aucune ne bloque l'appelant :

| Module | Fonctions publiques |
| --- | --- |
| `app` | `app_init(prio)`, `app_post_event(evt)`, `app_post_event_from_isr(evt)` |
| `strategy` | `strategy_init()`, `strategy_start()`, `strategy_handle_event(evt)` |
| `motion` | `motion_init(prio)`, `motion_set_speed(v, w)`, `motion_move(mm)`, `motion_turn(deg)`, `motion_stop()` |
| `bsp` | `bsp_init()`, `bsp_led_status()`, `bsp_servo_set_deg()`, `bsp_motor_enable()`, `bsp_motor_set()`, `bsp_encoder_read_delta()`, `bsp_get_tick_ms()` |
| `bsp_i2c` | `bsp_i2c_init()`, `bsp_i2c_lock(bus, timeout)`, `bsp_i2c_unlock(bus)` |
| `bsp_tof` | `bsp_tof_init(prio)` |
| `bsp_color` | `bsp_color_init(prio)`, `bsp_color_watch(on)`, `bsp_color_request()` |
| `bsp_power` | `bsp_power_init(prio)` |

Dans `main.c`, après les initialisations générées par CubeMX, nous créons les tâches dans cet ordre, puis nous démarrons l'ordonnanceur :

```c
bsp_init();            /* PWM, codeurs : pas de tâche */
bsp_i2c_init();        /* mutex des bus, avant les tâches qui les utilisent */

motion_init(5);        /* asservissement à 10 ms */
bsp_tof_init(4);       /* mesures courtes et fréquentes */
bsp_color_init(3);     /* proximité et couleur */
app_init(2);           /* objet actif : machine à états */
bsp_power_init(1);     /* énergie, toutes les secondes */
shell_init(1);         /* shell UART */

vTaskStartScheduler(); /* ne revient jamais */
```

L'objet actif reprend exactement la structure du TD4 : une structure singleton qui contient la file, la tâche et l'état de la machine, une tâche qui ne bloque que sur `xQueueReceive`, et des fonctions `post_event` qui envoient avec un timeout nul.

```c
static void app_task(void *unused)
{
    app_event_t evt;
    strategy_start(&app.strategy);
    for (;;) {
        xQueueReceive(app.events, &evt, portMAX_DELAY);    /* seul point de blocage */
        strategy_handle_event(&app.strategy, &evt);       /* traité jusqu'au bout */
    }
}
```

Nous nous sommes fixé trois règles :
- une fonction publique d'un objet actif ne bloque jamais (timeout 0) ;
- depuis une interruption, on n'utilise que les fonctions `_from_isr` ;
- un driver (`Drivers/drv_xxx`) ne connaît ni FreeRTOS ni l'application.

---

## 6. Prochaines étapes

La carte est validée, chaque périphérique fonctionne seul et l'architecture du code est posée. Jusqu'ici, chacun testait son composant dans un projet séparé ; la suite se fait ensemble, sur le robot complet :

1. **Assembler la partie mécanique** : monter la carte, la batterie, les moteurs et leurs codeurs, les deux capteurs de distance, le capteur de couleur au fond du logement en U, le servomoteur et sa barrière, puis câbler chaque module sur son connecteur.
2. **Réunir le code dans un seul projet** : rassembler les drivers testés séparément (`vl53l0x`, `apds9960`, `drv8833`, `bq25896`, `bq27220`, NeoPixel) dans le projet commun, avec FreeRTOS, les tâches de la BSP, l'objet actif et la machine à états. Nous codons cette intégration ensemble, pour que chacun connaisse l'ensemble du firmware.
3. **Régler le robot sur la table** : correcteur de vitesse des moteurs, distance parcourue par impulsion de codeur, angles de la barrière ouverte et fermée, seuil de proximité au fond du U, seuils des couleurs rouge et bleu, seuil de détection du bord de table.
4. **Valider le fonctionnement global**, niveau par niveau :
   - niveau 0 : le robot se déplace sur la table sans tomber ;
   - niveau 1 : il repère une canette, la fait entrer dans le U et lit sa couleur ;
   - niveau 2 : il ramène les canettes rouges et bleues dans leur zone et laisse les autres en place.
5. **Préparer le challenge du 15 janvier 2027.**
