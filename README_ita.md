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
  <a href="README_fra.md">Français</a> |
  <b>Italiano</b> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

**La console locale dell'apparato, su un display touch ESP32-P4.**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.0-D90429.svg" alt="Version: 0.1.0">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**Stato reale:** Questo repository è in una fase iniziale. Al banco, su hardware reale si è visto solo questo: scritto via USB su un display ESP32-P4 da 7 pollici, si avvia, mostra le sue pagine e risponde. Dietro non ci sono trasmettitore, FPGA né hardware RF, quindi nessun valore sullo schermo è una misura, e non c'è un driver per le strisce LED reali.

---

## 📋 In breve

| | |
|---|---|
| Versione | `0.1.0` |
| Maturità | Funzionante |
| Tecnologie | C++17, ESP-IDF 5.5 |
| Destinazione | Display touch ESP32-P4 |
| Licenza | GPL-3.0-or-later |
| Test | 37 (`ctest`) |

## 📡 Che cos'è

La console locale dell'apparato, su un display touch ESP32-P4.

SYNWAVE è un progetto di trasmettitore ed eccitatore digitale FM (87-108 MHz) e DAB (174-230 MHz) con uscita RF a basso livello per amplificatori esterni. Sono obiettivi di progetto, non valori misurati.

## 🧩 Architettura

<p align="center">
  <img src="images/architecture.svg" alt="Architettura" width="100%">
</p>

Raggiunge il modulo di calcolo con un collegamento USB dedicato, quello predefinito, oppure legge SYNWAVE-SERVER in rete. Non è un elemento di sicurezza: un dato scaduto è mostrato come scaduto, mai come zero o valido.

### Lo schermo

- Senza una persona connessa, lo schermo può solo silenziare, fermare e leggere. Chi accede con il PIN modifica le impostazioni e, solo se il server lo consente (disattivato di fabbrica), arma e poi trasmette tenendo premuto un pulsante. La RF risulta silenziata solo a conferma avvenuta.
- In rete usa il token di un utente che può leggere e silenziare, mai di un amministratore; l'HTTP in chiaro è rifiutato se non viene attivato. La password del Wi-Fi e il token sono conservati in una memoria non cifrata.
- Gli aggiornamenti da GitHub o da un pacchetto inviato allo schermo sono disattivati per impostazione predefinita, richiedono che qualcuno prema Installa e accettano solo un'immagine firmata e più recente di questo progetto, con ripristino.
- Le sue pagine: stato, cronologia, trasmettitore, potenza, FM e DAB con l'analizzatore RF, stazioni, allarmi con gli avvisi di palinsesto e RDS, impostazioni dell'apparato, rete, sistema con una procedura guidata, aggiornamento e impostazioni. Le pagine del server dicono ciò che non comunica e non riempiono nulla. Installare, riavviare, ripristinare e abilitare l'HTTP in chiaro richiedono un codice tecnico e una conferma.

`docs/PANEL.md`

## 🔧 Cosa c'è oggi

Firmware per un display ESP32-P4 da 7 pollici (1024 x 600) con pagine di stato, trasmettitore, audio, DAB, RDS, allarmi, rete, sistema, aggiornamenti e impostazioni, cinque temi e otto lingue; un nucleo C++ testato sul computer con la regola di validità temporale, il controllo dei LED del frontale (con simulatore) e il collegamento USB con il modulo di calcolo (`USB_PROTOCOL.md`). È compilato in CI e le sue schermate sono disegnate da un simulatore: su hardware reale si è visto solo questo: scritto su un display via USB, il display lo mostra e risponde; nient'altro vi è stato verificato, e non c'è ancora un driver per le strisce LED reali.

Dallo schermo si modificano anche le impostazioni RDS, il livello di uscita con il suo orario e il multiplex DAB+, ogni tipo di modifica con il proprio interruttore nelle impostazioni. Serve una persona con il permesso di configurare (una sessione con PIN non lo ha) e il server rifiuta un livello oltre il limite di licenza. Provato solo con test su computer e con il simulatore. Da esso si impostano anche gli ingressi e le uscite di rete del multiplex DAB e il codificatore esterno di un'emittente. La pagina delle uscite mostra le 8 uscite FM e le 4 DAB, simulate, e accende o spegne ciascuna con il codice tecnico e una conferma.

Quando non ci sono dati lo schermo dice perché (Wi-Fi, indirizzo, rotta, router, nome, certificato, token o il server stesso). I VU meter sono stereo a segmenti in dBFS con tenuta del picco, alimentati dal flusso rapido dei livelli del server; senza dati restano spenti e i livelli simulati sono segnalati. La pagina RDS ha i quattro profili dell'editor, e lo schermo mostra anche la ricezione EDI con i suoi interruttori, il profilo di calibrazione dell'analizzatore RF e i programmi del server. Solo test su host e immagini del simulatore.

La finestra della stazione sceglie l'encoder di ogni stazione tra quelli installati e mostra che cosa la codifica ora, e la lingua di una stazione si sceglie dall'intera tabella di ETSI TS 101 756, in lettere latine. La pagina del trasmettitore mostra la verifica preliminare del server, condizione per condizione, in sola lettura. È disegnata una pagina di allerta di emergenza (EWS), spenta di fabbrica, e SYNWAVE-SERVER ha le rotte che richiede (solo simulazione); non è mai stata provata con un server in esecuzione.

All'avvio lo schermo mostra il logo animato SYNWAVE con una barra di avanzamento che procede solo quando ogni passo è completato. Il menu è di cinque pulsanti (Stato, Segnale, RF, Allarmi, Manutenzione), la pagina Stato ha indicatori circolari, Segnale è uno schema del percorso del segnale e Informazioni porta il logo come distintivo. Le pagine solo FM o solo DAB seguono il profilo fissato in fabbrica per l'apparato e ciò che è acceso. Tramite il cavo USB riceve dal computer le impostazioni dei LED frontali e il tempo di blocco e riferisce che cosa mostrerebbero i suoi LED.

## 📸 Schermate

Disegnate dal simulatore di schermo di questo repository (`tests/screens`, workflow `Screen pictures (simulator)`): il vero codice dell'interfaccia eseguito su un computer con dati inventati. Non sono foto di un pannello; non mostrano lo schermo su una scheda.

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="Stato, con la richiesta di silenziare la RF" width="70%">
  <br>
  <sub>Stato, con la richiesta di silenziare la RF</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="La domanda prima di inviare la richiesta" width="70%">
  <br>
  <sub>La domanda prima di inviare la richiesta</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="RF silenziata, confermata" width="70%">
  <br>
  <sub>RF silenziata, confermata</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="Segnale: la catena dagli ingressi alle due uscite" width="70%">
  <br>
  <sub>Segnale: la catena dagli ingressi alle due uscite</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="Ascolto e livelli nei punti del percorso audio" width="70%">
  <br>
  <sub>Ascolto e livelli nei punti del percorso audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="Processore audio, FM e DAB separati" width="70%">
  <br>
  <sub>Processore audio, FM e DAB separati</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="Orologio: fuso orario e origine dell&#x27;ora" width="70%">
  <br>
  <sub>Orologio: fuso orario e origine dell'ora</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="Impostazioni sulla scheda di memoria" width="70%">
  <br>
  <sub>Impostazioni sulla scheda di memoria</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="Trasmettitore" width="70%">
  <br>
  <sub>Trasmettitore</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="Armato, ancora muto: tenere per trasmettere" width="70%">
  <br>
  <sub>Armato, ancora muto: tenere per trasmettere</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="Cronologia di una lettura" width="70%">
  <br>
  <sub>Cronologia di una lettura</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="Amplificatore di potenza: tutte le letture per istanza" width="70%">
  <br>
  <sub>Amplificatore di potenza: tutte le letture per istanza</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="Alimentatori e consumi" width="70%">
  <br>
  <sub>Alimentatori e consumi</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM: il segnale" width="70%">
  <br>
  <sub>FM: il segnale</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM: ingresso audio" width="70%">
  <br>
  <sub>FM: ingresso audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM: l&#x27;RDS in onda" width="70%">
  <br>
  <sub>FM: l'RDS in onda</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="Multiplex DAB" width="70%">
  <br>
  <sub>Multiplex DAB</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB: i servizi" width="70%">
  <br>
  <sub>DAB: i servizi</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB: uscite ETI, EDI e TIST" width="70%">
  <br>
  <sub>DAB: uscite ETI, EDI e TIST</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB: ricezione EDI e i suoi interruttori" width="70%">
  <br>
  <sub>DAB: ricezione EDI e i suoi interruttori</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="Stazioni e i loro ingressi audio" width="70%">
  <br>
  <sub>Stazioni e i loro ingressi audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="Tutte le uscite, ognuna con conferma" width="70%">
  <br>
  <sub>Tutte le uscite, ognuna con conferma</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="Profili RDS e nome della stazione" width="70%">
  <br>
  <sub>Profili RDS e nome della stazione</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="Livello di uscita, sotto il tetto della licenza" width="70%">
  <br>
  <sub>Livello di uscita, sotto il tetto della licenza</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="Accesso con nome utente e PIN" width="70%">
  <br>
  <sub>Accesso con nome utente e PIN</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="Allarmi e cronologia" width="70%">
  <br>
  <sub>Allarmi e cronologia</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="Riconoscere e cancellare, con accesso" width="70%">
  <br>
  <sub>Riconoscere e cancellare, con accesso</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="Analizzatore RF (simulato)" width="70%">
  <br>
  <sub>Analizzatore RF (simulato)</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="Impostazioni dell&#x27;apparato, gruppo RDS" width="70%">
  <br>
  <sub>Impostazioni dell'apparato, gruppo RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="La domanda prima di annullare l&#x27;ultima modifica" width="70%">
  <br>
  <sub>La domanda prima di annullare l'ultima modifica</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="Rete" width="70%">
  <br>
  <sub>Rete</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="Origine dei dati e server" width="70%">
  <br>
  <sub>Origine dei dati e server</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="Sistema, con le azioni protette" width="70%">
  <br>
  <sub>Sistema, con le azioni protette</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="Il codice tecnico prima di un&#x27;azione protetta" width="70%">
  <br>
  <sub>Il codice tecnico prima di un'azione protetta</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="Lingua, tema e luminosità" width="70%">
  <br>
  <sub>Lingua, tema e luminosità</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="Aggiornamenti" width="70%">
  <br>
  <sub>Aggiornamenti</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Stato nel tema Silver" width="70%">
  <br>
  <sub>Stato nel tema Silver</sub>
</p>

## 📊 Stato del progetto

| Voce | Stato |
|---|---|
| Struttura, test e CI | 🟡 |
| Funzioni | 🟡 |
| Validazione su hardware reale | 🟡 |

🟡 avviato, 💡 previsto, 🔴 non fatto.

## 📂 Struttura del repository

```text
SYNWAVE-HMI/
├── .github/
│       # Flussi di lavoro e modelli
├── core/
│       # Nucleo testato sul computer
├── docs/
│       # Documentazione e sorgenti delle figure
├── images/
│       # Banner, icona e figure
├── main/
│       # Applicazione firmware
├── tests/
│       # Test
├── tools/
│       # Strumenti e validatore
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # Questo documento in otto lingue
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # Contributi, condotta, sicurezza e supporto
├── .gitattributes, .gitignore
│       # Impostazioni Git
├── CMakeLists.txt, sdkconfig.defaults
│       # Configurazione di build
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # Avviatori per compilare, provare ed eseguire
├── CHANGELOG.md
│       # Cronologia delle modifiche
├── LICENSE
│       # Testo della licenza
└── synwave.project.json
        # Manifesto del progetto
```

<p align="center">
  <img src="images/repository-structure.svg" alt="Struttura del repository" width="100%">
</p>

## 🚀 Primi passi

Controllate il repository, poi compilate e provate. Le compilazioni vengono eseguite anche su GitHub Actions.

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ Sicurezza

Nulla trasmette per impostazione predefinita. Armare è distinto dal configurare, l'inibizione RF hardware indipendente ha l'ultima parola e un dato scaduto o mancante è sconosciuto, mai valido. Trasmettere richiede una licenza nella maggior parte dei paesi.

## 🔗 Repository collegati

**SYNWAVE** è formato da repository indipendenti. Ognuno ha la sua versione, i suoi test e il suo README; questa è l'intera famiglia:

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - Il modello comune di SYNWAVE: i contratti e le definizioni su cui si basano gli altri repository.
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - La documentazione pubblica di SYNWAVE e gli strumenti che disegnano il marchio e scrivono i README di tutti i repository.
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - Il server di SYNWAVE: il punto unico con cui parlano i client per API, stato e orchestrazione.
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - L'applicazione web per configurare e usare SYNWAVE da un computer.
* **SYNWAVE-HMI** (questo repository) - La console locale dell'apparato, su un display touch ESP32-P4.
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - Un pannello autonomo per il banco o la parete: uno schermo touch ESP32-P4 da 10,1 pollici che funziona da solo e raggiunge il server via Ethernet o Wi-Fi.
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - L'app Android per supervisionare e controllare SYNWAVE da telefono o tablet.
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - L'app per iPhone per supervisionare e controllare SYNWAVE, adattamento di quella Android.
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - L'app Wear OS per avvisi e un breve riepilogo dello stato al polso.
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - Acquisizione dei contenuti: sorgenti, buffer, ricampionamento e metadati prima della codifica.
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - I motori di codifica di SYNWAVE, sviluppati dal progetto.
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - Multiplazione secondo lo standard di diffusione, per FM e DAB.
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - Pianificazione e coordinamento dei servizi in onda: profili, continuità e failover.
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - Il confine tra i servizi e l'hardware: astrazione, driver e supervisione.
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - Il progetto FPGA: la parte in tempo reale del percorso del segnale e le sue protezioni hardware.
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - Controllo RF: profili, permesso di trasmissione, dati di calibrazione e telemetria.
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - Acquisizione e misura su un campione accoppiato del segnale in uscita.
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - I file di progetto della scheda carrier: convertitori, clock, RF a basso livello e interblocco.
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - Il progetto di stadi di potenza FM e DAB separati, con filtri e raffreddamento.
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - Il progetto di alimentatori, distribuzione in continua, protezioni e sequenza di accensione.
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - Il firmware dei controllori nei moduli: stadi di potenza, alimentatori e supervisore ausiliario.
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - L'immagine Linux del modulo di calcolo, con servizi, aggiornamenti e ripristino.
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - Distribuzione: pacchetti, firma, elenchi dei componenti, installazione e ripristino.
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - Strumenti di sviluppo: validatori, diagnostica, analisi dei log e ausili da laboratorio.
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - Simulatori, vettori di conformità e banchi di prova per tutto l'ecosistema.
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - Librerie client per i programmi che usano l'API pubblica di SYNWAVE.
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - Trova, installa e aggiorna i repository SYNWAVE su un computer, un progetto alla volta, da riga di comando o da una finestra in otto lingue.

## 👤 Autore

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 Licenza

Vedi [LICENSE](LICENSE) (GPL-3.0-or-later).
