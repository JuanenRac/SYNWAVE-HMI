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
  <b>Español</b> |
  <a href="README_deu.md">Deutsch</a> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

**La consola local del equipo, en una pantalla táctil ESP32-P4.**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.0-D90429.svg" alt="Version: 0.1.0">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**Estado real:** Este repositorio está en una fase inicial. En banco, en hardware real solo se ha visto esto: grabado por USB en una pantalla ESP32-P4 de 7 pulgadas, arranca, muestra sus páginas y responde. No hay transmisor, FPGA ni hardware de RF detrás, así que ningún valor de la pantalla es una medida, y no hay controlador para las tiras LED reales.

---

## 📋 De un vistazo

| | |
|---|---|
| Versión | `0.1.0` |
| Madurez | Funcional |
| Tecnología | C++17, ESP-IDF 5.5 |
| Destino | Pantalla táctil ESP32-P4 |
| Licencia | GPL-3.0-or-later |
| Pruebas | 37 (`ctest`) |

## 📡 Qué es

La consola local del equipo, en una pantalla táctil ESP32-P4.

SYNWAVE es un proyecto de transmisor y excitador digital FM (87-108 MHz) y DAB (174-230 MHz) con salida RF de bajo nivel para amplificadores externos. Son objetivos de diseño, no cifras medidas.

## 🧩 Arquitectura

<p align="center">
  <img src="images/architecture.svg" alt="Arquitectura" width="100%">
</p>

Llega al módulo de cómputo por un enlace USB dedicado, el predeterminado, o lee SYNWAVE-SERVER por la red. No es un elemento de seguridad: un dato caducado se muestra como caducado, nunca como cero ni como correcto.

### La pantalla

- Sin nadie identificado, la pantalla solo silencia, para y lee. Una persona que entra con su PIN cambia ajustes y, solo si el servidor lo permite (desactivado de fábrica), arma y después emite manteniendo pulsado un botón. La RF solo se muestra silenciada cuando eso está confirmado.
- Por la red usa el token de un usuario que pueda leer y silenciar, nunca un administrador; HTTP sin cifrar se rechaza salvo que se active. La contraseña de la Wi-Fi y el token se guardan en una memoria sin cifrar.
- Las actualizaciones desde GitHub o desde un paquete enviado a la pantalla vienen apagadas, exigen que alguien pulse Instalar y solo admiten una imagen firmada y más nueva de este proyecto, con vuelta atrás.
- Sus páginas: estado, historial, transmisor, potencia, FM y DAB con el analizador RF, emisoras, alarmas con avisos de programación y RDS, ajustes del equipo, red, sistema con un asistente de puesta en marcha, actualizar y ajustes. Las páginas que muestran el servidor dicen lo que este no informa y no rellenan nada. Instalar, reiniciar, restablecer los ajustes y permitir HTTP sin cifrar piden un código de técnico y una confirmación.

`docs/PANEL.md`

## 🔧 Qué hay hoy

Firmware para una pantalla ESP32-P4 de 7 pulgadas (1024 x 600) con páginas de estado, transmisor, audio, DAB, RDS, alarmas, red, sistema, actualizaciones y ajustes, cinco temas y ocho idiomas; un núcleo C++ probado en el ordenador con la regla de caducidad, el control de los LED del frontal (con simulador) y el enlace USB con el módulo de cómputo (`USB_PROTOCOL.md`). Se compila en CI y sus pantallas las dibuja un simulador: en hardware real solo se ha visto esto: grabado por USB en una pantalla, esta lo muestra y responde; nada más se ha comprobado en ella, y todavía no hay controlador para las tiras de LED reales.

Desde la pantalla se cambian además los ajustes RDS, el nivel de salida con su horario y el múltiplex DAB+, cada tipo de cambio con su propio interruptor en los ajustes. Hace falta una persona con permiso de configurar (una sesión de PIN no lo tiene) y el servidor rechaza un nivel por encima del límite de licencia. Probado solo con pruebas en el ordenador y el simulador. Desde ella se fijan también las entradas y salidas de red del múltiplex DAB y el codificador externo de una emisora. Su página de salidas muestra las 8 salidas FM y las 4 DAB, simuladas, y enciende o apaga cada una con el código de técnico y una confirmación.

Cuando no hay datos, la pantalla dice por qué (Wi-Fi, dirección, ruta, router, nombre, certificado, token o el propio servidor). Los vúmetros son estéreo segmentados en dBFS con retención de pico, alimentados por el flujo rápido de niveles del servidor; sin datos quedan apagados y los niveles simulados van marcados. La página RDS tiene los cuatro perfiles del editor, y la pantalla muestra además la recepción EDI con sus interruptores, el perfil de calibración del analizador de RF y los programas del servidor. Solo pruebas de host e imágenes del simulador.

La ventana de la emisora elige el codificador de cada emisora entre los instalados y muestra cuál la codifica ahora, y el idioma de una emisora se elige de la tabla completa de ETSI TS 101 756, en letras latinas. La página del transmisor muestra la comprobación previa del servidor, condición a condición, solo de lectura. Hay dibujada una página de aviso de emergencia (EWS), apagada de fábrica, y SYNWAVE-SERVER tiene las rutas que pide (solo simulación); nunca se ha probado contra un servidor en marcha.

Al arrancar, la pantalla muestra el logotipo animado de SYNWAVE con una barra de progreso que solo avanza cuando cada paso se ha completado. El menú son cinco botones (Estado, Señal, RF, Alarmas, Mantenimiento), Estado tiene indicadores circulares, Señal es un diagrama del camino de la señal y Acerca de lleva el logotipo como insignia. Las páginas que son solo de FM o solo de DAB siguen el perfil que la fábrica fijó para el equipo y lo que está encendido. Por el cable USB recibe del ordenador los ajustes de los LED del frontal y del tiempo de bloqueo, e informa de lo que mostrarían sus LED.

## 📸 Capturas de pantalla

Dibujadas por el simulador de pantalla de este repositorio (`tests/screens`, workflow `Screen pictures (simulator)`): el código real de la interfaz ejecutado en un ordenador con datos inventados. No son fotos de un panel; no muestran la pantalla en una placa.

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="Estado, con la petición de silenciar la RF" width="70%">
  <br>
  <sub>Estado, con la petición de silenciar la RF</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="La pregunta antes de enviar la petición" width="70%">
  <br>
  <sub>La pregunta antes de enviar la petición</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="RF silenciada, confirmada" width="70%">
  <br>
  <sub>RF silenciada, confirmada</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="Señal: la cadena desde las entradas hasta las dos salidas" width="70%">
  <br>
  <sub>Señal: la cadena desde las entradas hasta las dos salidas</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="Escucha y vúmetros en los puntos del recorrido del audio" width="70%">
  <br>
  <sub>Escucha y vúmetros en los puntos del recorrido del audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="Procesador de audio, FM y DAB por separado" width="70%">
  <br>
  <sub>Procesador de audio, FM y DAB por separado</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="Reloj: zona horaria y origen de la hora" width="70%">
  <br>
  <sub>Reloj: zona horaria y origen de la hora</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="Ajustes en la tarjeta de memoria" width="70%">
  <br>
  <sub>Ajustes en la tarjeta de memoria</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="Transmisor" width="70%">
  <br>
  <sub>Transmisor</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="Armado y aún en silencio: mantener para emitir" width="70%">
  <br>
  <sub>Armado y aún en silencio: mantener para emitir</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="Historial de una lectura" width="70%">
  <br>
  <sub>Historial de una lectura</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="Amplificador de potencia: todas las lecturas por instancia" width="70%">
  <br>
  <sub>Amplificador de potencia: todas las lecturas por instancia</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="Fuentes de alimentación y consumo" width="70%">
  <br>
  <sub>Fuentes de alimentación y consumo</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM: la señal" width="70%">
  <br>
  <sub>FM: la señal</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM: entrada de audio" width="70%">
  <br>
  <sub>FM: entrada de audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM: el RDS en antena" width="70%">
  <br>
  <sub>FM: el RDS en antena</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="Múltiplex DAB" width="70%">
  <br>
  <sub>Múltiplex DAB</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB: los servicios" width="70%">
  <br>
  <sub>DAB: los servicios</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB: salidas ETI, EDI y TIST" width="70%">
  <br>
  <sub>DAB: salidas ETI, EDI y TIST</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB: recepción EDI y sus interruptores" width="70%">
  <br>
  <sub>DAB: recepción EDI y sus interruptores</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="Emisoras y sus entradas de audio" width="70%">
  <br>
  <sub>Emisoras y sus entradas de audio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="Todas las salidas, cada una con confirmación" width="70%">
  <br>
  <sub>Todas las salidas, cada una con confirmación</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="Perfiles RDS y el nombre de la emisora" width="70%">
  <br>
  <sub>Perfiles RDS y el nombre de la emisora</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="Nivel de salida, bajo el techo de la licencia" width="70%">
  <br>
  <sub>Nivel de salida, bajo el techo de la licencia</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="Identificación con usuario y PIN" width="70%">
  <br>
  <sub>Identificación con usuario y PIN</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="Alarmas e historial" width="70%">
  <br>
  <sub>Alarmas e historial</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="Reconocer y borrar, con alguien identificado" width="70%">
  <br>
  <sub>Reconocer y borrar, con alguien identificado</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="Analizador RF (simulado)" width="70%">
  <br>
  <sub>Analizador RF (simulado)</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="Ajustes del equipo, el grupo RDS" width="70%">
  <br>
  <sub>Ajustes del equipo, el grupo RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="La pregunta antes de deshacer el último cambio" width="70%">
  <br>
  <sub>La pregunta antes de deshacer el último cambio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="Red" width="70%">
  <br>
  <sub>Red</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="Origen de los datos y servidor" width="70%">
  <br>
  <sub>Origen de los datos y servidor</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="Sistema, con las acciones protegidas" width="70%">
  <br>
  <sub>Sistema, con las acciones protegidas</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="El código de técnico antes de una acción protegida" width="70%">
  <br>
  <sub>El código de técnico antes de una acción protegida</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="Idioma, tema y brillo" width="70%">
  <br>
  <sub>Idioma, tema y brillo</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="Actualizaciones" width="70%">
  <br>
  <sub>Actualizaciones</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Estado con el tema Silver" width="70%">
  <br>
  <sub>Estado con el tema Silver</sub>
</p>

## 📊 Estado del proyecto

| Elemento | Estado |
|---|---|
| Estructura, pruebas y CI | 🟡 |
| Funciones | 🟡 |
| Validación en hardware real | 🟡 |

🟡 empezado, 💡 previsto, 🔴 sin hacer.

## 📂 Estructura del repositorio

```text
SYNWAVE-HMI/
├── .github/
│       # Flujos de trabajo y plantillas
├── core/
│       # Núcleo probado en el ordenador
├── docs/
│       # Documentación y fuentes de las figuras
├── images/
│       # Banner, icono y figuras
├── main/
│       # Aplicación del firmware
├── tests/
│       # Pruebas
├── tools/
│       # Herramientas y validador del repositorio
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # Este documento en ocho idiomas
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # Contribución, conducta, seguridad y soporte
├── .gitattributes, .gitignore
│       # Ajustes de Git
├── CMakeLists.txt, sdkconfig.defaults
│       # Configuración de compilación
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # Lanzadores para compilar, probar y ejecutar
├── CHANGELOG.md
│       # Historial de cambios
├── LICENSE
│       # Texto de la licencia
└── synwave.project.json
        # Manifiesto del proyecto
```

<p align="center">
  <img src="images/repository-structure.svg" alt="Estructura del repositorio" width="100%">
</p>

## 🚀 Primeros pasos

Comprueba el repositorio y después compílalo y pruébalo. Las compilaciones se ejecutan además en GitHub Actions.

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ Seguridad

Nada transmite por defecto. Armar es distinto de configurar, la inhibición de RF por hardware, independiente, tiene la última palabra y un dato caducado o ausente es desconocido, nunca correcto. Transmitir requiere licencia en la mayoría de países.

## 🔗 Repositorios relacionados

**SYNWAVE** está formado por repositorios independientes. Cada uno tiene su versión, sus pruebas y su README; esta es la familia completa:

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - El modelo común de SYNWAVE: los contratos y definiciones sobre los que se construyen los demás repositorios.
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - La documentación pública de SYNWAVE y las herramientas que dibujan la marca y escriben los README de todos los repositorios.
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - El servidor de SYNWAVE: el punto único con el que hablan los clientes para la API, el estado y la orquestación.
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - La aplicación web para configurar y operar SYNWAVE desde un ordenador.
* **SYNWAVE-HMI** (este repositorio) - La consola local del equipo, en una pantalla táctil ESP32-P4.
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - Un panel independiente para el banco o la pared: una pantalla táctil ESP32-P4 de 10,1 pulgadas que funciona sola y llega al servidor por Ethernet o Wi-Fi.
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - La aplicación Android para supervisar y controlar SYNWAVE desde un móvil o una tableta.
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - La aplicación para iPhone para supervisar y controlar SYNWAVE, adaptación de la de Android.
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - La aplicación Wear OS para alertas y un resumen breve del estado en la muñeca.
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - Ingesta de medios: fuentes, búferes, remuestreo y metadatos antes de codificar.
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - Los motores de codificación de SYNWAVE, desarrollados por el proyecto.
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - Multiplexación según cada estándar de difusión, para FM y DAB.
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - Planificación y coordinación de los servicios en emisión: perfiles, continuidad y conmutación por fallo.
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - La frontera entre los servicios y el hardware: abstracción, controladores y supervisión.
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - El diseño de la FPGA: la parte de tiempo real del camino de la señal y sus protecciones en hardware.
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - Control de RF: perfiles, permiso para transmitir, datos de calibración y telemetría.
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - Adquisición y medida sobre una muestra acoplada de la señal de salida.
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - Los ficheros de diseño de la placa portadora: conversores, relojes, RF de bajo nivel y enclavamiento.
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - El diseño de las etapas de potencia FM y DAB por separado, con sus filtros y refrigeración.
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - El diseño de las fuentes, la distribución en continua, las protecciones y el orden de encendido.
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - El firmware de los controladores de los módulos: etapas de potencia, fuentes y supervisor auxiliar.
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - La imagen Linux del módulo de cómputo, con sus servicios, actualización y recuperación.
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - Entrega: empaquetado, firma, listas de componentes, despliegue y vuelta atrás.
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - Herramientas de desarrollo: validadores, diagnóstico, análisis de registros y ayudas de laboratorio.
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - Simuladores, vectores de conformidad y bancos de prueba para todo el ecosistema.
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - Librerías cliente para programas que usan la API pública de SYNWAVE.
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - Busca, instala y actualiza los repositorios de SYNWAVE en un ordenador, un proyecto cada vez, desde la línea de comandos o una ventana en ocho idiomas.

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 Licencia

Consulte [LICENSE](LICENSE) (GPL-3.0-or-later).
