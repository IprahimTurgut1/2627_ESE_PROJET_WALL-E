# Firmware du robot Wall-E

Ce dossier contient le projet unique du robot : tous les drivers que nous avions validés séparément pendant le bring-up, FreeRTOS, les tâches de la BSP, l'objet actif, la machine à états, l'asservissement des moteurs et le shell de réglage. L'architecture est celle décrite dans la partie 5 du README principal, reprise du TD4 (`td4_complete`).

Le projet compile sans erreur ni avertissement (`-Wall`) avec arm-none-eabi-gcc 13.3 :

| Mémoire | Utilisée | Disponible |
| --- | --- | --- |
| Flash | 89 Ko | 128 Ko |
| RAM | 22 Ko, dont 16 Ko de tas FreeRTOS | 32 Ko |

## Arborescence

```
wall_e/
├── wall_e.ioc                 configuration CubeMX (broches, horloges, FreeRTOS)
├── CMakeLists.txt             sources et dossiers d'en-têtes du projet
├── Core/                      code généré par CubeMX, main.c
├── Middlewares/               FreeRTOS (CMSIS_V1, comme dans les TD)
├── Drivers/
│   ├── STM32G4xx_HAL_Driver/  HAL de ST
│   ├── CMSIS/
│   ├── drv_vl53l0x/           capteur de distance, changement d'adresse
│   ├── drv_apds9960/          capteur de couleur et de proximité
│   ├── drv_drv8833/           pont en H (sans HAL : on lui passe des fonctions)
│   ├── drv_bq25896/           chargeur
│   ├── drv_bq27220/           jauge de batterie
│   └── drv_neopixel/          anneau NeoPixel (repris du TD)
├── bsp/
│   ├── Inc/robot_config.h     tous les paramètres à régler sur le robot
│   ├── bsp.c                  LED, servomoteur, moteurs, codeurs, NeoPixel, EXTI
│   ├── bsp_uart.c             printf et réception du shell sur l'UART du ST-LINK
│   ├── bsp_i2c.c              un mutex par bus I2C
│   ├── bsp_tof.c              tâche TOF : deux VL53L0X sur l'I2C2
│   ├── bsp_color.c            tâche COLOR : APDS-9960 au fond du U
│   └── bsp_power.c            tâche POWER : chargeur, jauge, USB
├── shell/                     shell des TD (version objet du TD6)
└── app/
    ├── Inc/events.h           types d'événements
    ├── app.c                  objet actif : file privée, tâche APP
    ├── app_timers.c           timers logiciels (repris du TD4)
    ├── strategy.c             machine à états du robot
    ├── motion.c               tâche MOTION : PI de vitesse et odométrie à 10 ms
    └── app_shell.c            tâche SHELL : commandes de test et de réglage
```

Chaque dossier sépare ses en-têtes (`Inc/`) et ses sources (`Src/`). Les règles du README principal s'appliquent : un driver ne connaît ni FreeRTOS ni l'application, seule la BSP touche à la HAL et aux broches, et aucune fonction publique d'un objet actif ne bloque.

## Compiler et flasher

En ligne de commande, depuis ce dossier :

```
cmake --preset Debug
cmake --build --preset Debug
STM32_Programmer_CLI -c port=SWD -w build/Debug/wall_e.elf -v -rst
```

Le projet s'ouvre aussi directement avec l'extension STM32 de VS Code, pour laquelle CubeMX génère ce format CMake.

Au démarrage, le terminal série (115200 bauds, 8N1, port du ST-LINK) affiche :

```
===== Wall-E : robot Garbage Collector =====
Taches creees, demarrage de l'ordonnanceur
TOF : deux capteurs prets (0x30 et 0x29)
COLOR : APDS-9960 pret
POWER : chargeur pret, jauge prete
[APP] INIT -> ATTENTE
===== Shell Wall-E (h : aide) =====
```

Si une ligne indique un échec, le capteur correspondant n'a pas répondu : vérifier son câble avant d'aller plus loin. Si la LED STATUS clignote vite, le programme s'est arrêté dans `Error_Handler` : erreur d'initialisation, débordement de pile ou tas vide.

## Commandes du shell

| Commande | Rôle |
| --- | --- |
| `h` | Liste des commandes |
| `s` | Démarre la mission (`EVT_START`) |
| `x` | Arrête le robot, retour en ATTENTE (`EVT_STOP`) |
| `e` | État courant de la machine à états |
| `d` | Distances des deux ToF, en mm |
| `c` | Mesure de couleur : proximité, canaux R, G, B, C et couleur reconnue |
| `b` | Tension, courant et charge de la batterie, USB, état de charge, défauts du chargeur |
| `p` | Position estimée par l'odométrie (x, y, angle) |
| `m <v> <w>` | Vitesse continue : v en mm/s, w en mrad/s ; `m` seul arrête les moteurs |
| `a <mm>` | Avance d'une distance (négative pour reculer) |
| `t <deg>` | Tourne sur place (positif vers la gauche) |
| `g o`, `g f`, `g <deg>` | Barrière ouverte, fermée, ou à un angle donné |
| `n <r> <g> <b>` | Couleur de l'anneau NeoPixel |
| `k` | Mémoire libre du tas FreeRTOS |

Les commandes de mouvement (`m`, `a`, `t`, `g`) sont faites pour le réglage, robot en ATTENTE : si la mission tourne, la machine à états reprend la main au prochain événement.

## Réglages sur le robot

Tous les paramètres sont dans `bsp/Inc/robot_config.h`, préfixés par `CFG_`. Les valeurs actuelles sont des estimations : elles doivent être mesurées une fois la mécanique montée. Nous proposons cet ordre, chaque étape s'appuyant sur la précédente :

| Étape | Paramètres | Méthode |
| --- | --- | --- |
| 1. Sens des moteurs et des codeurs | `CFG_MOTOR_*_INVERT`, `CFG_ENCODER_*_INVERT` | Robot sur cales, `m 100 0` : les deux roues doivent tourner vers l'avant ; `p` doit donner un x qui augmente |
| 2. Distance par impulsion | `CFG_TICKS_PER_MM` | `a 1000`, mesurer la distance réelle au mètre, corriger proportionnellement |
| 3. Entraxe | `CFG_WHEEL_BASE_MM` | `t 360` : si le robot tourne trop, augmenter l'entraxe ; s'il ne tourne pas assez, le diminuer |
| 4. Correcteur de vitesse | `CFG_SPEED_MAX_MM_S`, `CFG_PI_KP`, `CFG_PI_KI` | `m 150 0` puis `p` à intervalles réguliers : vitesse stable, sans oscillation, roues synchronisées |
| 5. Barrière | `CFG_BARRIER_OPEN_DEG`, `CFG_BARRIER_CLOSED_DEG`, `CFG_BARRIER_MOVE_MS` | `g <deg>` jusqu'à trouver les deux positions, puis mesurer le temps de manoeuvre |
| 6. ToF | `CFG_CAN_SEEN_MM`, `CFG_CAN_ALIGN_TOL_MM`, `CFG_EDGE_MM` | `d` avec la table seule, une canette centrée devant, puis le robot au bord de la table |
| 7. Capteur de couleur | `CFG_PROX_CAN_INSIDE`, `CFG_COLOR_*` | `c` sans canette, puis avec une canette rouge, bleue et d'une autre couleur au fond du U |
| 8. Zones de dépôt | `CFG_ZONE_*` | Coordonnées en mm dans le repère de départ du robot (x devant, y à gauche) |
| 9. Stratégie | `CFG_SEARCH_*`, `CFG_APPROACH_*`, `CFG_BACKUP_MM`, `CFG_ESCAPE_DEG` | Essais de mission complets avec `s` et `x` |

Deux points restent à vérifier sur le robot monté :
- **les ToF voient-ils la canette capturée ?** Si oui, pendant le TRANSPORT elle serait prise pour un obstacle. Il faut alors mettre `CFG_TRANSPORT_AVOID_CANS` à 0 ;
- **la précision de l'odométrie** : le robot retrouve les zones uniquement par l'odométrie, depuis son point de départ. Un glissement des roues décale la position ; la commande `p` après un aller-retour permet de mesurer l'erreur.

## Robustesse de la machine à états

Nous avons ajouté trois protections par rapport à la première version :
- chaque temporisation a son propre timer, et chaque déplacement son numéro, transmis par `EVT_MOVE_DONE`. Un événement arrivé en retard, après un changement d'état, ne peut donc pas déclencher la mauvaise transition ;
- une canette vue à l'intérieur d'une zone est déjà déposée : la RECHERCHE l'ignore (garde `[hors des zones]`), et le robot tourne de 120° après chaque dépôt pour ne pas la reprendre ;
- un bord de table détecté pendant le TRANSPORT, près de la zone visée, signifie que la zone est au bord : le robot dépose la canette au lieu d'éviter.

La machine à états a été testée sur PC, en compilant `strategy.c` avec des fonctions de remplacement pour la BSP et `motion` : capture d'une canette rouge avec évitement pendant le transport, dépôt au bord de la table, canette déposée ignorée, rejet d'une canette d'une autre couleur, batterie faible puis recharge, défaut moteur.

## Notes sur la configuration CubeMX

Le fichier `wall_e.ioc` reprend la configuration validée pendant le bring-up, avec ce que demande FreeRTOS :
- FreeRTOS en CMSIS_V1, tas de 16 Ko, détection des débordements de pile ;
- TIM6 comme base de temps de la HAL, le SysTick étant réservé à FreeRTOS ;
- interruption de l'USART2 activée pour le shell ;
- priorité 5 pour toutes les interruptions qui appellent FreeRTOS (EXTI15_10, DMA1 canal 1, USART2), conformément à `configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY`.

Après une régénération, le code placé entre les balises `USER CODE` est conservé. Deux remarques :
- la tâche `defaultTask` créée par CubeMX n'est jamais lancée : `main` démarre l'ordonnanceur lui-même après avoir créé nos tâches ;
- le timer de l'anneau NeoPixel (TIM15) est généré avec ARR = 65535 ; `np_init()` le règle à 212 au démarrage (800 kHz).

Les étiquettes de PB12 et PB15 sont inversées dans le `.ioc` : PB12, nommée `CHG_PG`, est en réalité CHG_OTG, et PB15, nommée `CHG_PGB15`, est le vrai CHG_PG (actif bas). Le code lit bien PB15 ; il faudra corriger les noms dans CubeMX.
