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
  <b>Deutsch</b> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

**Die lokale Bedienkonsole des Geräts auf einem ESP32-P4-Touchdisplay.**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.0-D90429.svg" alt="Version: 0.1.0">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**Ehrlicher Stand:** Dieses Repository ist in einer frühen Phase. Am Prüftisch wurde auf echter Hardware nur dies beobachtet: per USB auf ein 7-Zoll-Display mit ESP32-P4 geschrieben, startet der Bildschirm, zeigt seine Seiten und reagiert. Dahinter gibt es weder Sender noch FPGA noch HF-Hardware, daher ist kein Wert auf dem Bildschirm eine Messung, und für die echten LED-Streifen gibt es keinen Treiber.

---

## 📋 Auf einen Blick

| | |
|---|---|
| Version | `0.1.0` |
| Reifegrad | Funktionsfähig |
| Technik | C++17, ESP-IDF 5.5 |
| Ziel | ESP32-P4-Touchdisplay |
| Lizenz | GPL-3.0-or-later |
| Tests | 37 (`ctest`) |

## 📡 Worum es geht

Die lokale Bedienkonsole des Geräts auf einem ESP32-P4-Touchdisplay.

SYNWAVE ist ein Projekt für einen digitalen FM- (87-108 MHz) und DAB-Sender und -Steuersender (174-230 MHz) mit HF-Kleinsignalausgang für externe Verstärker. Es sind Entwurfsziele, keine Messwerte.

## 🧩 Architektur

<p align="center">
  <img src="images/architecture.svg" alt="Architektur" width="100%">
</p>

Es erreicht das Rechenmodul über eine eigene USB-Verbindung, die Voreinstellung, oder liest SYNWAVE-SERVER über das Netzwerk. Es ist kein Sicherheitselement: Veraltete Werte erscheinen als veraltet, nie als null oder gültig.

### Der Bildschirm

- Ohne angemeldete Person kann der Bildschirm nur stummschalten, stoppen und lesen. Wer sich mit PIN anmeldet, ändert Einstellungen und kann, nur wenn der Server es erlaubt (ab Werk aus), scharfschalten und dann durch Gedrückthalten senden. Die HF gilt erst nach Bestätigung als stumm.
- Über das Netzwerk verwendet er das Token eines Benutzers, der lesen und stummschalten darf, nie eines Administrators; unverschlüsseltes HTTP wird abgelehnt, solange es nicht eingeschaltet ist. WLAN-Passwort und Token liegen in einem unverschlüsselten Speicher.
- Updates aus GitHub oder aus einem an den Bildschirm gesendeten Paket sind standardmäßig aus, verlangen, dass jemand Installieren drückt, und akzeptieren nur ein signiertes, neueres Abbild dieses Projekts, mit Rückfall.
- Seine Seiten: Status, Verlauf, Sender, Leistung, FM und DAB mit HF-Analysator, Programme, Alarme mit Hinweisen zu Programmplan und RDS, Geräteeinstellungen, Netzwerk, System mit Einrichtungsassistent, Aktualisierung und Einstellungen. Die Serverseiten sagen, was er nicht meldet, und füllen nichts auf. Installieren, Neustart, Zurücksetzen und unverschlüsseltes HTTP verlangen einen Technikercode und eine Bestätigung.

`docs/PANEL.md`

## 🔧 Was heute vorhanden ist

Firmware für ein 7-Zoll-Display mit ESP32-P4 (1024 x 600) mit Seiten für Zustand, Sender, Audio, DAB, RDS, Alarme, Netzwerk, System, Updates und Einstellungen, fünf Themes und acht Sprachen; ein auf dem Rechner getesteter C++-Kern mit der Aktualitätsregel, der LED-Steuerung der Frontplatte (mit Simulator) und der USB-Verbindung zum Rechenmodul (`USB_PROTOCOL.md`). Es wird in der CI gebaut und seine Bildschirme zeichnet ein Simulator: auf echter Hardware ist nur so viel gesehen worden: über USB auf ein Display geschrieben, zeigt es die Firmware an und reagiert; sonst wurde darauf nichts geprüft, und für die echten LED-Streifen gibt es noch keinen Treiber.

Am Bildschirm lassen sich außerdem die RDS-Einstellungen, der Ausgangspegel mit Zeitplan und der DAB+-Multiplex ändern, jede Art von Änderung mit eigenem Schalter in den Einstellungen. Nötig ist eine Person mit dem Recht zum Konfigurieren (eine PIN-Sitzung hat es nicht), und der Server lehnt einen Pegel über der lizenzierten Grenze ab. Nur mit Rechnertests und dem Simulator erprobt. Auch die Netzwerkein- und -ausgänge des DAB-Multiplex und der externe Encoder eines Senders werden dort eingestellt. Die Seite der Ausgänge zeigt die 8 UKW- und 4 DAB-Ausgänge (simuliert) und schaltet jeden mit Technikercode und Bestätigung.

Ohne Daten sagt der Bildschirm, warum (WLAN, Adresse, Route, Router, Name, Zertifikat, Token oder der Server selbst). Die Pegelanzeigen sind segmentierte Stereoanzeigen in dBFS mit Spitzenwerthaltung, gespeist vom schnellen Pegelstrom des Servers; ohne Daten bleiben sie dunkel, simulierte Pegel sind gekennzeichnet. Die RDS-Seite hat die vier Editorprofile; außerdem zeigt der Bildschirm den EDI-Empfang mit seinen Schaltern, das Kalibrierprofil des HF-Analysators und die Programme des Servers. Nur Host-Tests und Bilder aus dem Simulator.

Das Senderfenster wählt den Encoder jedes Senders unter den installierten und zeigt, was ihn gerade codiert, und die Sprache eines Senders wird aus der ganzen Tabelle von ETSI TS 101 756 gewählt, in lateinischen Buchstaben. Die Senderseite zeigt die Vorabprüfung des Servers, Bedingung für Bedingung, nur lesend. Eine Seite für Katastrophenwarnungen (EWS) ist gezeichnet, ab Werk aus, und SYNWAVE-SERVER hat die benötigten Routen (nur Simulation); gegen einen laufenden Server wurde sie nie erprobt.

Beim Start zeigt der Bildschirm das animierte SYNWAVE-Logo mit einem Fortschrittsbalken, der nur weiterläuft, wenn ein Schritt wirklich erledigt ist. Das Menü besteht aus fünf Tasten (Status, Signal, RF, Alarme, Wartung), die Statusseite hat Rundanzeigen, Signal ist ein Schaubild des Signalwegs, und die Info-Seite trägt das Logo als Plakette. Reine UKW- oder DAB-Seiten richten sich nach dem im Werk festgelegten Geräteprofil und danach, was eingeschaltet ist. Über das USB-Kabel übernimmt er vom Rechner die Einstellungen der Front-LEDs und die Sperrzeit und meldet, was seine LEDs anzeigen würden.

## 📸 Bildschirmfotos

Gezeichnet vom Bildschirmsimulator dieses Repositorys (`tests/screens`, Workflow `Screen pictures (simulator)`): der echte Oberflächencode, auf einem Computer mit erfundenen Daten ausgeführt. Es sind keine Fotos eines Panels; sie zeigen den Bildschirm nicht auf einer Platine.

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="Status mit der Anforderung zum Stummschalten der HF" width="70%">
  <br>
  <sub>Status mit der Anforderung zum Stummschalten der HF</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="Rückfrage vor dem Senden der Anforderung" width="70%">
  <br>
  <sub>Rückfrage vor dem Senden der Anforderung</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="HF stummgeschaltet, bestätigt" width="70%">
  <br>
  <sub>HF stummgeschaltet, bestätigt</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="Signal: die Kette von den Eingängen bis zu den zwei Ausgängen" width="70%">
  <br>
  <sub>Signal: die Kette von den Eingängen bis zu den zwei Ausgängen</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="Mithören und Pegelmesser an den Punkten des Audiowegs" width="70%">
  <br>
  <sub>Mithören und Pegelmesser an den Punkten des Audiowegs</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="Audioprozessor, FM und DAB getrennt" width="70%">
  <br>
  <sub>Audioprozessor, FM und DAB getrennt</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="Uhr: Zeitzone und Zeitquelle" width="70%">
  <br>
  <sub>Uhr: Zeitzone und Zeitquelle</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="Einstellungen auf der Speicherkarte" width="70%">
  <br>
  <sub>Einstellungen auf der Speicherkarte</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="Sender" width="70%">
  <br>
  <sub>Sender</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="Scharf, noch stumm: zum Senden halten" width="70%">
  <br>
  <sub>Scharf, noch stumm: zum Senden halten</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="Verlauf eines Messwerts" width="70%">
  <br>
  <sub>Verlauf eines Messwerts</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="Leistungsverstärker: alle Messwerte je Instanz" width="70%">
  <br>
  <sub>Leistungsverstärker: alle Messwerte je Instanz</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="Netzteile und Verbrauch" width="70%">
  <br>
  <sub>Netzteile und Verbrauch</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM: das Signal" width="70%">
  <br>
  <sub>FM: das Signal</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM: Audioeingang" width="70%">
  <br>
  <sub>FM: Audioeingang</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM: das gesendete RDS" width="70%">
  <br>
  <sub>FM: das gesendete RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="DAB-Multiplex" width="70%">
  <br>
  <sub>DAB-Multiplex</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB: die Dienste" width="70%">
  <br>
  <sub>DAB: die Dienste</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB: Ausgänge ETI, EDI und TIST" width="70%">
  <br>
  <sub>DAB: Ausgänge ETI, EDI und TIST</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB: EDI-Empfang und seine Schalter" width="70%">
  <br>
  <sub>DAB: EDI-Empfang und seine Schalter</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="Sender und ihre Audioeingänge" width="70%">
  <br>
  <sub>Sender und ihre Audioeingänge</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="Alle Ausgänge, jeder mit Bestätigung geschaltet" width="70%">
  <br>
  <sub>Alle Ausgänge, jeder mit Bestätigung geschaltet</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="RDS-Profile und der Sendername" width="70%">
  <br>
  <sub>RDS-Profile und der Sendername</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="Ausgangspegel unter der lizenzierten Obergrenze" width="70%">
  <br>
  <sub>Ausgangspegel unter der lizenzierten Obergrenze</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="Anmeldung mit Benutzername und PIN" width="70%">
  <br>
  <sub>Anmeldung mit Benutzername und PIN</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="Alarme und Verlauf" width="70%">
  <br>
  <sub>Alarme und Verlauf</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="Quittieren und Löschen, angemeldet" width="70%">
  <br>
  <sub>Quittieren und Löschen, angemeldet</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="HF-Analysator (simuliert)" width="70%">
  <br>
  <sub>HF-Analysator (simuliert)</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="Geräteeinstellungen, Gruppe RDS" width="70%">
  <br>
  <sub>Geräteeinstellungen, Gruppe RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="Rückfrage vor dem Rückgängigmachen der letzten Änderung" width="70%">
  <br>
  <sub>Rückfrage vor dem Rückgängigmachen der letzten Änderung</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="Netzwerk" width="70%">
  <br>
  <sub>Netzwerk</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="Datenquelle und Server" width="70%">
  <br>
  <sub>Datenquelle und Server</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="System mit den geschützten Aktionen" width="70%">
  <br>
  <sub>System mit den geschützten Aktionen</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="Der Technikercode vor einer geschützten Aktion" width="70%">
  <br>
  <sub>Der Technikercode vor einer geschützten Aktion</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="Sprache, Design und Helligkeit" width="70%">
  <br>
  <sub>Sprache, Design und Helligkeit</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="Aktualisierungen" width="70%">
  <br>
  <sub>Aktualisierungen</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Status im Design Silver" width="70%">
  <br>
  <sub>Status im Design Silver</sub>
</p>

## 📊 Projektstatus

| Punkt | Stand |
|---|---|
| Struktur, Tests und CI | 🟡 |
| Funktionen | 🟡 |
| Prüfung auf echter Hardware | 🟡 |

🟡 begonnen, 💡 geplant, 🔴 nicht erfolgt.

## 📂 Aufbau des Repositorys

```text
SYNWAVE-HMI/
├── .github/
│       # Workflows und Vorlagen
├── core/
│       # Auf dem Rechner getesteter Kern
├── docs/
│       # Dokumentation und Grafikquellen
├── images/
│       # Banner, Symbol und Grafiken
├── main/
│       # Firmware-Anwendung
├── tests/
│       # Tests
├── tools/
│       # Werkzeuge und Prüfskript
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # Dieses Dokument in acht Sprachen
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # Mitarbeit, Verhalten, Sicherheit und Support
├── .gitattributes, .gitignore
│       # Git-Einstellungen
├── CMakeLists.txt, sdkconfig.defaults
│       # Build-Konfiguration
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # Startskripte für Bauen, Testen und Ausführen
├── CHANGELOG.md
│       # Änderungsverlauf
├── LICENSE
│       # Lizenztext
└── synwave.project.json
        # Projektmanifest
```

<p align="center">
  <img src="images/repository-structure.svg" alt="Aufbau des Repositorys" width="100%">
</p>

## 🚀 Erste Schritte

Prüfen Sie das Repository, dann bauen und testen Sie es. Builds laufen auch in GitHub Actions.

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ Sicherheit

Standardmäßig wird nichts gesendet. Scharfschalten ist vom Konfigurieren getrennt, die unabhängige Hardware-HF-Sperre hat das letzte Wort, und ein veralteter oder fehlender Wert ist unbekannt, nie gültig. Senden erfordert in den meisten Ländern eine Lizenz.

## 🔗 Verwandte Repositorys

**SYNWAVE** besteht aus unabhängigen Repositorys. Jedes hat seine eigene Version, eigene Tests und ein eigenes README; das ist die ganze Familie:

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - Das gemeinsame Modell von SYNWAVE: die Verträge und Definitionen, auf denen die anderen Repositorys aufbauen.
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - Die öffentliche Dokumentation von SYNWAVE und die Werkzeuge, die die Marke zeichnen und die README-Dateien aller Repositorys schreiben.
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - Der Server von SYNWAVE: der einzige Ansprechpunkt der Clients für API, Zustand und Orchestrierung.
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - Die Webanwendung, um SYNWAVE von einem Computer aus zu konfigurieren und zu bedienen.
* **SYNWAVE-HMI** (dieses Repository) - Die lokale Bedienkonsole des Geräts auf einem ESP32-P4-Touchdisplay.
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - Ein eigenständiges Bedienpult für Werkbank oder Wand: ein 10,1-Zoll-Touchbildschirm mit ESP32-P4, der für sich allein arbeitet und den Server über Ethernet oder WLAN erreicht.
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - Die Android-App, um SYNWAVE vom Telefon oder Tablet aus zu überwachen und zu steuern.
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - Die iPhone-App, um SYNWAVE zu überwachen und zu steuern, eine Portierung der Android-App.
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - Die Wear-OS-App für Warnungen und eine kurze Statusübersicht am Handgelenk.
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - Medieneingang: Quellen, Puffer, Resampling und Metadaten vor der Codierung.
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - Die projekteigenen Codierungs-Engines von SYNWAVE.
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - Multiplexing je nach Rundfunkstandard, für FM und DAB.
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - Planung und Koordination der ausgestrahlten Dienste: Profile, Kontinuität und Ausfallumschaltung.
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - Die Grenze zwischen Diensten und Hardware: Abstraktion, Treiber und Überwachung.
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - Das FPGA-Design: der Echtzeitteil des Signalwegs und seine Schutzlogik.
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - HF-Steuerung: Profile, Sendefreigabe, Kalibrierdaten und Telemetrie.
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - Erfassung und Messung an einer ausgekoppelten Probe des Ausgangssignals.
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - Die Entwurfsdateien der Trägerplatine: Wandler, Takte, HF-Kleinsignal und Verriegelung.
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - Der Entwurf getrennter FM- und DAB-Endstufen mit Filtern und Kühlung.
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - Der Entwurf von Stromversorgung, Gleichstromverteilung, Schutz und Einschaltreihenfolge.
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - Die Firmware der Controller in den Modulen: Endstufenpaletten, Netzteile und Hilfsüberwachung.
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - Das Linux-Abbild des Rechenmoduls mit Diensten, Aktualisierung und Wiederherstellung.
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - Auslieferung: Paketierung, Signierung, Komponentenlisten, Bereitstellung und Rücknahme.
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - Entwicklerwerkzeuge: Prüfer, Diagnose, Protokollanalyse und Laborhilfen.
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - Simulatoren, Konformitätsvektoren und Prüfstände für das gesamte Ökosystem.
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - Client-Bibliotheken für Programme, die die öffentliche API von SYNWAVE nutzen.
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - Findet, installiert und aktualisiert die SYNWAVE-Repositorys auf einem Rechner, Projekt für Projekt, per Kommandozeile oder in einem Fenster in acht Sprachen.

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 Lizenz

Siehe [LICENSE](LICENSE) (GPL-3.0-or-later).
