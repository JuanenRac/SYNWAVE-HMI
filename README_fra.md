<!-- =============================================================================
SYNWAVE-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/SYNWAVE_BANNER.svg" alt="SYNWAVE-HMI banner" width="100%">
</p>

# SYNWAVE-HMI

<p align="center">
  <a href="README.md">English</a> |
  <a href="README_spa.md">Español</a> |
  <a href="README_deu.md">Deutsch</a> |
  <b>Français</b> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

**La console locale de l'équipement, sur un écran tactile ESP32-P4.**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.1-D90429.svg" alt="Version: 0.1.1">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**État réel:** Ce dépôt en est à ses débuts. Au banc, voici la seule chose vue sur du matériel réel : écrit par USB sur un écran ESP32-P4 de 7 pouces, il démarre, affiche ses pages et répond. Il n'y a ni émetteur, ni FPGA, ni matériel RF derrière : aucune valeur à l'écran n'est une mesure, et il n'existe pas de pilote pour les vrais rubans de LED.

---

## 📋 En un coup d'œil

| | |
|---|---|
| Version | `0.1.1` |
| Maturité | Fonctionnel |
| Technologies | C++17, ESP-IDF 5.5 |
| Cible | Écran tactile ESP32-P4 |
| Licence | GPL-3.0-or-later |
| Tests | 37 (`ctest`) |

## 📡 De quoi il s'agit

La console locale de l'équipement, sur un écran tactile ESP32-P4.

SYNWAVE est un projet d'émetteur-excitateur numérique FM (87-108 MHz) et DAB (174-230 MHz) avec une sortie RF bas niveau pour amplificateurs externes. Ce sont des objectifs de conception, non des mesures.

## 🧩 Architecture

<p align="center">
  <img src="images/architecture.svg" alt="Architecture" width="100%">
</p>

Elle atteint le module de calcul par une liaison USB dédiée, choisie par défaut, ou lit SYNWAVE-SERVER par le réseau. Ce n'est pas un élément de sécurité : une valeur périmée est affichée comme telle, jamais comme zéro ou valide.

### L'écran

- Sans personne connectée, l'écran ne fait que couper, arrêter et lire. Une personne connectée avec son PIN modifie les réglages et, seulement si le serveur l'autorise (désactivé d'usine), arme puis émet en maintenant un bouton. La RF n'est montrée coupée qu'une fois confirmée.
- Par le réseau, il utilise le jeton d'un utilisateur autorisé à lire et à couper, jamais d'un administrateur ; le HTTP non chiffré est refusé tant qu'il n'est pas activé. Le mot de passe Wi-Fi et le jeton sont gardés dans une mémoire non chiffrée.
- Les mises à jour depuis GitHub ou depuis un paquet envoyé à l'écran sont désactivées par défaut, exigent qu'une personne appuie sur Installer et n'acceptent qu'une image signée et plus récente de ce projet, avec retour arrière.
- Ses pages : état, historique, émetteur, puissance, FM et DAB avec l'analyseur RF, stations, alarmes avec les avis de programme et de RDS, réglages de l'équipement, réseau, système avec un assistant de mise en service, mise à jour et réglages. Les pages du serveur disent ce qu'il ne fournit pas et n'inventent rien. Installer, redémarrer, réinitialiser et autoriser le HTTP non chiffré demandent un code technicien et une confirmation.

`docs/PANEL.md`

## 🔧 Ce qui existe aujourd'hui

Micrologiciel pour un écran ESP32-P4 de 7 pouces (1024 x 600) avec des pages d'état, d'émetteur, d'audio, de DAB, de RDS, d'alarmes, de réseau, de système, de mises à jour et de réglages, cinq thèmes et huit langues ; un cœur C++ testé sur ordinateur avec la règle de fraîcheur, la commande des LED de la façade (avec simulateur) et la liaison USB avec le module de calcul (`USB_PROTOCOL.md`). Il est compilé en CI et ses écrans sont dessinés par un simulateur : sur du matériel réel, seul ceci a été constaté : écrit sur un écran par USB, l'écran l'affiche et répond ; rien d'autre n'y a été vérifié, et il n'y a pas encore de pilote pour les vrais bandeaux de LED.

Les réglages RDS, le niveau de sortie avec sa programmation et le multiplex DAB+ se modifient aussi depuis l'écran, chaque sorte de modification ayant son interrupteur dans les réglages. Il faut une personne autorisée à configurer (une session par PIN ne l'est pas), et le serveur refuse un niveau au-dessus de la limite de licence. Essayé seulement avec des tests sur ordinateur et le simulateur. On y règle aussi les entrées et sorties réseau du multiplex DAB et l'encodeur externe d'une station. Sa page des sorties montre les 8 sorties FM et les 4 DAB, simulées, et active ou coupe chacune avec le code technicien et une confirmation.

Sans données, l'écran dit pourquoi (Wi-Fi, adresse, route, routeur, nom, certificat, jeton ou le serveur lui-même). Les vumètres sont stéréo, segmentés, en dBFS avec maintien de crête, alimentés par le flux rapide de niveaux du serveur ; sans données ils restent éteints et les niveaux simulés sont signalés. La page RDS a les quatre profils d'édition, et l'écran montre aussi la réception EDI avec ses interrupteurs, le profil d'étalonnage de l'analyseur RF et les programmes du serveur. Tests sur ordinateur et images du simulateur seulement.

La fenêtre de la station choisit l'encodeur de chaque station parmi ceux installés et montre ce qui la code en ce moment, et la langue d'une station se choisit dans toute la table d'ETSI TS 101 756, en lettres latines. La page de l'émetteur montre la vérification préalable du serveur, condition par condition, en lecture seule. Une page d'alerte d'urgence (EWS) est dessinée, désactivée d'origine, et SYNWAVE-SERVER a les routes qu'elle demande (simulation seulement) ; elle n'a jamais été essayée contre un serveur en marche.

Au démarrage, l'écran affiche le logo animé SYNWAVE avec une barre de progression qui n'avance que lorsqu'une étape est terminée. Le menu compte cinq boutons (État, Signal, RF, Alarmes, Maintenance), la page État a des cadrans, Signal est un schéma du trajet du signal et À propos porte le logo en écusson. Les pages propres à la FM ou au DAB suivent le profil fixé en usine pour l'équipement et ce qui est activé. Par le câble USB, il reçoit de l'ordinateur les réglages des LED de façade et le délai de verrouillage, et indique ce que ses LED montreraient.

## 📸 Captures d'écran

Dessinées par le simulateur d'écran de ce dépôt (`tests/screens`, workflow `Screen pictures (simulator)`) : le vrai code de l'interface exécuté sur un ordinateur avec des données inventées. Ce ne sont pas des photos d'un panneau ; elles ne montrent pas l'écran sur une carte.

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="État, avec la demande de coupure de la RF" width="70%">
  <br>
  <sub>État, avec la demande de coupure de la RF</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="La question avant l&#x27;envoi de la demande" width="70%">
  <br>
  <sub>La question avant l'envoi de la demande</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="RF coupée, confirmée" width="70%">
  <br>
  <sub>RF coupée, confirmée</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="Signal : la chaîne des entrées aux deux sorties" width="70%">
  <br>
  <sub>Signal : la chaîne des entrées aux deux sorties</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="Écoute et vumètres aux points du trajet audio" width="70%">
  <br>
  <sub>Écoute et vumètres aux points du trajet audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="Processeur audio, FM et DAB séparés" width="70%">
  <br>
  <sub>Processeur audio, FM et DAB séparés</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="Horloge : fuseau horaire et source de l&#x27;heure" width="70%">
  <br>
  <sub>Horloge : fuseau horaire et source de l'heure</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="Réglages sur la carte mémoire" width="70%">
  <br>
  <sub>Réglages sur la carte mémoire</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="Émetteur" width="70%">
  <br>
  <sub>Émetteur</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="Armé, encore muet : maintenir pour émettre" width="70%">
  <br>
  <sub>Armé, encore muet : maintenir pour émettre</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="Historique d’une mesure" width="70%">
  <br>
  <sub>Historique d’une mesure</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="Amplificateur de puissance : toutes les mesures par instance" width="70%">
  <br>
  <sub>Amplificateur de puissance : toutes les mesures par instance</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="Alimentations et consommation" width="70%">
  <br>
  <sub>Alimentations et consommation</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM : le signal" width="70%">
  <br>
  <sub>FM : le signal</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM : entrée audio" width="70%">
  <br>
  <sub>FM : entrée audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM : le RDS à l&#x27;antenne" width="70%">
  <br>
  <sub>FM : le RDS à l'antenne</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="Multiplex DAB" width="70%">
  <br>
  <sub>Multiplex DAB</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB : les services" width="70%">
  <br>
  <sub>DAB : les services</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB : sorties ETI, EDI et TIST" width="70%">
  <br>
  <sub>DAB : sorties ETI, EDI et TIST</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB : réception EDI et ses interrupteurs" width="70%">
  <br>
  <sub>DAB : réception EDI et ses interrupteurs</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="Stations et leurs entrées audio" width="70%">
  <br>
  <sub>Stations et leurs entrées audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="Toutes les sorties, chacune avec confirmation" width="70%">
  <br>
  <sub>Toutes les sorties, chacune avec confirmation</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="Profils RDS et nom de la station" width="70%">
  <br>
  <sub>Profils RDS et nom de la station</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="Niveau de sortie, sous le plafond autorisé" width="70%">
  <br>
  <sub>Niveau de sortie, sous le plafond autorisé</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="Connexion avec un nom d&#x27;utilisateur et un PIN" width="70%">
  <br>
  <sub>Connexion avec un nom d'utilisateur et un PIN</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="Alarmes et historique" width="70%">
  <br>
  <sub>Alarmes et historique</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="Acquitter et effacer, connecté" width="70%">
  <br>
  <sub>Acquitter et effacer, connecté</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="Analyseur RF (simulé)" width="70%">
  <br>
  <sub>Analyseur RF (simulé)</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="Réglages de l&#x27;équipement, groupe RDS" width="70%">
  <br>
  <sub>Réglages de l'équipement, groupe RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="La question avant d&#x27;annuler la dernière modification" width="70%">
  <br>
  <sub>La question avant d'annuler la dernière modification</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="Réseau" width="70%">
  <br>
  <sub>Réseau</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="Source des données et serveur" width="70%">
  <br>
  <sub>Source des données et serveur</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="Système, avec les actions protégées" width="70%">
  <br>
  <sub>Système, avec les actions protégées</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="Le code technicien avant une action protégée" width="70%">
  <br>
  <sub>Le code technicien avant une action protégée</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="Langue, thème et luminosité" width="70%">
  <br>
  <sub>Langue, thème et luminosité</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="Mises à jour" width="70%">
  <br>
  <sub>Mises à jour</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="État dans le thème Silver" width="70%">
  <br>
  <sub>État dans le thème Silver</sub>
</p>

## 📊 État du projet

| Élément | État |
|---|---|
| Structure, tests et CI | 🟡 |
| Fonctions | 🟡 |
| Validation sur matériel réel | 🟡 |

🟡 commencé, 💡 prévu, 🔴 non fait.

## 📂 Structure du dépôt

```text
SYNWAVE-HMI/
├── .github/
│       # Flux de travail et modèles
├── core/
│       # Cœur testé sur ordinateur
├── docs/
│       # Documentation et sources des figures
├── images/
│       # Bannière, icône et figures
├── main/
│       # Application du micrologiciel
├── tests/
│       # Tests
├── tools/
│       # Outils et validateur du dépôt
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # Ce document en huit langues
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # Contribution, conduite, sécurité et assistance
├── .gitattributes, .gitignore
│       # Réglages Git
├── CMakeLists.txt, sdkconfig.defaults
│       # Configuration de compilation
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # Lanceurs de compilation, test et exécution
├── CHANGELOG.md
│       # Historique des changements
├── LICENSE
│       # Texte de la licence
└── synwave.project.json
        # Manifeste du projet
```

<p align="center">
  <img src="images/repository-structure.svg" alt="Structure du dépôt" width="100%">
</p>

## 🚀 Prise en main

Vérifiez le dépôt, puis compilez et testez. Les compilations s'exécutent aussi sur GitHub Actions.

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ Sécurité

Rien n'émet par défaut. L'armement est distinct de la configuration, l'inhibition RF matérielle indépendante a le dernier mot, et une valeur périmée ou absente est inconnue, jamais valide. Émettre exige une autorisation dans la plupart des pays.

## 🔗 Dépôts liés

**SYNWAVE** est composé de dépôts indépendants. Chacun a sa version, ses tests et son README ; voici toute la famille :

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - Le modèle commun de SYNWAVE : les contrats et définitions sur lesquels reposent les autres dépôts.
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - La documentation publique de SYNWAVE et les outils qui dessinent la marque et écrivent les README de tous les dépôts.
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - Le serveur de SYNWAVE : le point unique auquel les clients s'adressent pour l'API, l'état et l'orchestration.
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - L'application web pour configurer et exploiter SYNWAVE depuis un ordinateur.
* **SYNWAVE-HMI** (ce dépôt) - La console locale de l'équipement, sur un écran tactile ESP32-P4.
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - Un panneau autonome pour l'établi ou le mur : un écran tactile ESP32-P4 de 10,1 pouces qui fonctionne seul et joint le serveur par Ethernet ou Wi-Fi.
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - L'application Android pour superviser et piloter SYNWAVE depuis un téléphone ou une tablette.
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - L'application iPhone pour superviser et piloter SYNWAVE, portage de l'application Android.
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - L'application Wear OS pour les alertes et un bref résumé de l'état au poignet.
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - Acquisition des médias : sources, tampons, rééchantillonnage et métadonnées avant l'encodage.
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - Les moteurs d'encodage de SYNWAVE, développés par le projet.
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - Multiplexage selon la norme de diffusion, pour la FM et le DAB.
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - Planification et coordination des services diffusés : profils, continuité et bascule.
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - La frontière entre les services et le matériel : abstraction, pilotes et supervision.
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - La conception FPGA : la partie temps réel du trajet du signal et ses protections matérielles.
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - Contrôle RF : profils, autorisation d'émettre, données d'étalonnage et télémétrie.
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - Acquisition et mesure sur un échantillon couplé du signal de sortie.
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - Les fichiers de conception de la carte porteuse : convertisseurs, horloges, RF bas niveau et verrouillage.
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - La conception d'étages de puissance FM et DAB séparés, avec filtres et refroidissement.
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - La conception des alimentations, de la distribution continue, des protections et de l'ordre de mise sous tension.
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - Le micrologiciel des contrôleurs des modules : étages de puissance, alimentations et superviseur auxiliaire.
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - L'image Linux du module de calcul, avec ses services, ses mises à jour et sa récupération.
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - Livraison : empaquetage, signature, listes de composants, déploiement et retour arrière.
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - Outils de développement : validateurs, diagnostic, analyse de journaux et aides de laboratoire.
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - Simulateurs, vecteurs de conformité et bancs d'essai pour tout l'écosystème.
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - Bibliothèques clientes pour les programmes qui utilisent l'API publique de SYNWAVE.
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - Trouve, installe et met à jour les dépôts SYNWAVE sur un ordinateur, un projet à la fois, en ligne de commande ou dans une fenêtre en huit langues.

## 👤 Auteur

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 Licence

Voir [LICENSE](LICENSE) (GPL-3.0-or-later).
