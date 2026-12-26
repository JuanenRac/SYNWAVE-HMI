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
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <b>Português</b>
</p>

**A consola local do equipamento, num ecrã tátil ESP32-P4.**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.0-D90429.svg" alt="Version: 0.1.0">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**Estado real:** Este repositório está numa fase inicial. Em bancada, em hardware real só se viu isto: gravado por USB num ecrã ESP32-P4 de 7 polegadas, arranca, mostra as suas páginas e responde. Não há emissor, FPGA nem hardware de RF por trás, por isso nenhum valor no ecrã é uma medição, e não há controlador para as fitas LED reais.

---

## 📋 Resumo

| | |
|---|---|
| Versão | `0.1.0` |
| Maturidade | Funcional |
| Tecnologia | C++17, ESP-IDF 5.5 |
| Destino | Ecrã tátil ESP32-P4 |
| Licença | GPL-3.0-or-later |
| Testes | 37 (`ctest`) |

## 📡 O que é

A consola local do equipamento, num ecrã tátil ESP32-P4.

O SYNWAVE é um projeto de emissor e excitador digital FM (87-108 MHz) e DAB (174-230 MHz) com saída RF de baixo nível para amplificadores externos. São objetivos de desenho, não valores medidos.

## 🧩 Arquitetura

<p align="center">
  <img src="images/architecture.svg" alt="Arquitetura" width="100%">
</p>

Chega ao módulo de computação por uma ligação USB dedicada, a predefinida, ou lê o SYNWAVE-SERVER pela rede. Não é um elemento de segurança: um valor desatualizado aparece como tal, nunca como zero nem como bom.

### O ecrã

- Sem ninguém autenticado, o ecrã apenas silencia, para e lê. Quem inicia sessão com o PIN altera ajustes e, só quando o servidor o permite (desligado de fábrica), arma e depois emite mantendo premido um botão. A RF só aparece silenciada quando isso está confirmado.
- Pela rede usa o token de um utilizador que possa ler e silenciar, nunca de um administrador; o HTTP sem cifra é recusado enquanto não for ligado. A palavra-passe do Wi-Fi e o token ficam numa memória não cifrada.
- As atualizações a partir do GitHub ou de um pacote enviado ao ecrã vêm desligadas, exigem que alguém carregue em Instalar e só aceitam uma imagem assinada e mais recente deste projeto, com reversão.
- As suas páginas: estado, histórico, emissor, potência, FM e DAB com o analisador RF, estações, alarmes com avisos de programação e RDS, ajustes do equipamento, rede, sistema com um assistente de instalação, atualizar e ajustes. As páginas do servidor dizem o que este não indica e não inventam nada. Instalar, reiniciar, repor os ajustes e permitir HTTP sem cifra pedem um código de técnico e uma confirmação.

`docs/PANEL.md`

## 🔧 O que existe hoje

Firmware para um ecrã ESP32-P4 de 7 polegadas (1024 x 600) com páginas de estado, emissor, áudio, DAB, RDS, alarmes, rede, sistema, atualizações e definições, cinco temas e oito idiomas; um núcleo C++ testado no computador com a regra de atualidade, o controlo dos LED frontais (com simulador) e a ligação USB ao módulo de computação (`USB_PROTOCOL.md`). É compilado em CI e os seus ecrãs são desenhados por um simulador: em hardware real só se viu isto: gravado por USB num ecrã, o ecrã mostra-o e responde; nada mais foi verificado nele, e ainda não há controlador para as fitas de LED reais.

No ecrã alteram-se também as definições RDS, o nível de saída com o seu horário e o múltiplex DAB+, cada tipo de alteração com o seu interruptor nas definições. É precisa uma pessoa com permissão para configurar (uma sessão por PIN não a tem), e o servidor recusa um nível acima do limite licenciado. Experimentado apenas com testes no computador e com o simulador. Nele definem-se também as entradas e saídas de rede do múltiplex DAB e o codificador externo de uma estação. A página de saídas mostra as 8 saídas FM e as 4 DAB, simuladas, e liga ou desliga cada uma com o código de técnico e uma confirmação.

Quando não há dados, o ecrã diz porquê (Wi-Fi, endereço, rota, router, nome, certificado, token ou o próprio servidor). Os medidores de nível são estéreo segmentados em dBFS com retenção de pico, alimentados pelo fluxo rápido de níveis do servidor; sem dados ficam apagados e os níveis simulados são assinalados. A página RDS tem os quatro perfis do editor, e o ecrã mostra ainda a receção EDI com os seus interruptores, o perfil de calibração do analisador de RF e os programas do servidor. Apenas testes no computador e imagens do simulador.

A janela da estação escolhe o codificador de cada estação entre os instalados e mostra o que a codifica agora, e o idioma de uma estação escolhe-se na tabela completa da ETSI TS 101 756, em letras latinas. A página do transmissor mostra a verificação prévia do servidor, condição a condição, apenas de leitura. Há uma página de aviso de emergência (EWS) desenhada, desligada de origem, e o SYNWAVE-SERVER tem as rotas que ela pede (apenas simulação); nunca foi experimentada contra um servidor em funcionamento.

No arranque, o ecrã mostra o logótipo animado da SYNWAVE com uma barra de progresso que só avança quando cada passo está concluído. O menu tem cinco botões (Estado, Sinal, RF, Alarmes, Manutenção), a página Estado tem mostradores circulares, Sinal é um diagrama do caminho do sinal e Acerca de apresenta o logótipo como distintivo. As páginas só de FM ou só de DAB seguem o perfil fixado de fábrica para o equipamento e o que está ligado. Pelo cabo USB recebe do computador as definições dos LED frontais e o tempo de bloqueio e indica o que os seus LED mostrariam.

## 📸 Capturas de ecrã

Desenhadas pelo simulador de ecrã deste repositório (`tests/screens`, workflow `Screen pictures (simulator)`): o código real da interface executado num computador com dados inventados. Não são fotografias de um painel; não mostram o ecrã numa placa.

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="Estado, com o pedido para silenciar a RF" width="70%">
  <br>
  <sub>Estado, com o pedido para silenciar a RF</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="A pergunta antes de enviar o pedido" width="70%">
  <br>
  <sub>A pergunta antes de enviar o pedido</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="RF silenciada, confirmada" width="70%">
  <br>
  <sub>RF silenciada, confirmada</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="Sinal: a cadeia das entradas até às duas saídas" width="70%">
  <br>
  <sub>Sinal: a cadeia das entradas até às duas saídas</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="Escuta e medidores nos pontos do percurso do áudio" width="70%">
  <br>
  <sub>Escuta e medidores nos pontos do percurso do áudio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="Processador de áudio, FM e DAB em separado" width="70%">
  <br>
  <sub>Processador de áudio, FM e DAB em separado</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="Relógio: fuso horário e origem da hora" width="70%">
  <br>
  <sub>Relógio: fuso horário e origem da hora</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="Definições no cartão de memória" width="70%">
  <br>
  <sub>Definições no cartão de memória</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="Emissor" width="70%">
  <br>
  <sub>Emissor</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="Armado, ainda em silêncio: manter para emitir" width="70%">
  <br>
  <sub>Armado, ainda em silêncio: manter para emitir</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="Histórico de uma leitura" width="70%">
  <br>
  <sub>Histórico de uma leitura</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="Amplificador de potência: todas as leituras por instância" width="70%">
  <br>
  <sub>Amplificador de potência: todas as leituras por instância</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="Fontes de alimentação e consumo" width="70%">
  <br>
  <sub>Fontes de alimentação e consumo</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM: o sinal" width="70%">
  <br>
  <sub>FM: o sinal</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM: entrada de áudio" width="70%">
  <br>
  <sub>FM: entrada de áudio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM: o RDS no ar" width="70%">
  <br>
  <sub>FM: o RDS no ar</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="Multiplex DAB" width="70%">
  <br>
  <sub>Multiplex DAB</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB: os serviços" width="70%">
  <br>
  <sub>DAB: os serviços</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB: saídas ETI, EDI e TIST" width="70%">
  <br>
  <sub>DAB: saídas ETI, EDI e TIST</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB: receção EDI e os seus interruptores" width="70%">
  <br>
  <sub>DAB: receção EDI e os seus interruptores</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="Estações e as suas entradas de áudio" width="70%">
  <br>
  <sub>Estações e as suas entradas de áudio</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="Todas as saídas, cada uma com confirmação" width="70%">
  <br>
  <sub>Todas as saídas, cada uma com confirmação</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="Perfis RDS e o nome da estação" width="70%">
  <br>
  <sub>Perfis RDS e o nome da estação</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="Nível de saída, abaixo do limite licenciado" width="70%">
  <br>
  <sub>Nível de saída, abaixo do limite licenciado</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="Início de sessão com utilizador e PIN" width="70%">
  <br>
  <sub>Início de sessão com utilizador e PIN</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="Alarmes e histórico" width="70%">
  <br>
  <sub>Alarmes e histórico</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="Reconhecer e limpar, com sessão" width="70%">
  <br>
  <sub>Reconhecer e limpar, com sessão</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="Analisador RF (simulado)" width="70%">
  <br>
  <sub>Analisador RF (simulado)</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="Definições do equipamento, grupo RDS" width="70%">
  <br>
  <sub>Definições do equipamento, grupo RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="A pergunta antes de anular a última alteração" width="70%">
  <br>
  <sub>A pergunta antes de anular a última alteração</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="Rede" width="70%">
  <br>
  <sub>Rede</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="Origem dos dados e servidor" width="70%">
  <br>
  <sub>Origem dos dados e servidor</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="Sistema, com as ações protegidas" width="70%">
  <br>
  <sub>Sistema, com as ações protegidas</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="O código de técnico antes de uma ação protegida" width="70%">
  <br>
  <sub>O código de técnico antes de uma ação protegida</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="Idioma, tema e brilho" width="70%">
  <br>
  <sub>Idioma, tema e brilho</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="Atualizações" width="70%">
  <br>
  <sub>Atualizações</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Estado no tema Silver" width="70%">
  <br>
  <sub>Estado no tema Silver</sub>
</p>

## 📊 Estado do projeto

| Item | Estado |
|---|---|
| Estrutura, testes e CI | 🟡 |
| Funcionalidades | 🟡 |
| Validação em hardware real | 🟡 |

🟡 iniciado, 💡 previsto, 🔴 por fazer.

## 📂 Estrutura do repositório

```text
SYNWAVE-HMI/
├── .github/
│       # Fluxos de trabalho e modelos
├── core/
│       # Núcleo testado no computador
├── docs/
│       # Documentação e fontes das figuras
├── images/
│       # Banner, ícone e figuras
├── main/
│       # Aplicação do firmware
├── tests/
│       # Testes
├── tools/
│       # Ferramentas e validador
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # Este documento em oito idiomas
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # Contribuição, conduta, segurança e apoio
├── .gitattributes, .gitignore
│       # Definições do Git
├── CMakeLists.txt, sdkconfig.defaults
│       # Configuração de compilação
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # Lançadores para compilar, testar e executar
├── CHANGELOG.md
│       # Histórico de alterações
├── LICENSE
│       # Texto da licença
└── synwave.project.json
        # Manifesto do projeto
```

<p align="center">
  <img src="images/repository-structure.svg" alt="Estrutura do repositório" width="100%">
</p>

## 🚀 Primeiros passos

Verifique o repositório e depois compile e teste. As compilações também correm no GitHub Actions.

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ Segurança

Nada emite por omissão. Armar é distinto de configurar, a inibição de RF por hardware, independente, tem a última palavra, e um valor desatualizado ou em falta é desconhecido, nunca bom. Emitir exige licença na maioria dos países.

## 🔗 Repositórios relacionados

**SYNWAVE** é composto por repositórios independentes. Cada um tem a sua versão, os seus testes e o seu README; esta é a família completa:

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - O modelo comum do SYNWAVE: os contratos e definições em que os outros repositórios assentam.
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - A documentação pública do SYNWAVE e as ferramentas que desenham a marca e escrevem os README de todos os repositórios.
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - O servidor do SYNWAVE: o ponto único com que os clientes falam para a API, o estado e a orquestração.
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - A aplicação web para configurar e operar o SYNWAVE a partir de um computador.
* **SYNWAVE-HMI** (este repositório) - A consola local do equipamento, num ecrã tátil ESP32-P4.
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - Um painel autónomo para a bancada ou a parede: um ecrã tátil ESP32-P4 de 10,1 polegadas que funciona sozinho e chega ao servidor por Ethernet ou Wi-Fi.
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - A aplicação Android para supervisionar e controlar o SYNWAVE a partir de um telemóvel ou tablet.
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - A aplicação para iPhone para supervisionar e controlar o SYNWAVE, uma adaptação da versão Android.
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - A aplicação Wear OS para alertas e um resumo breve do estado no pulso.
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - Ingestão de média: fontes, buffers, reamostragem e metadados antes da codificação.
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - Os motores de codificação do SYNWAVE, desenvolvidos pelo projeto.
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - Multiplexagem conforme a norma de difusão, para FM e DAB.
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - Planeamento e coordenação dos serviços no ar: perfis, continuidade e comutação em falha.
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - A fronteira entre os serviços e o hardware: abstração, controladores e supervisão.
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - O desenho da FPGA: a parte de tempo real do caminho do sinal e as suas proteções em hardware.
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - Controlo de RF: perfis, permissão para emitir, dados de calibração e telemetria.
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - Aquisição e medição sobre uma amostra acoplada do sinal de saída.
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - Os ficheiros de desenho da placa de suporte: conversores, relógios, RF de baixo nível e encravamento.
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - O desenho de andares de potência FM e DAB separados, com filtros e arrefecimento.
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - O desenho das fontes, da distribuição em corrente contínua, das proteções e da ordem de arranque.
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - O firmware dos controladores dos módulos: andares de potência, fontes e supervisor auxiliar.
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - A imagem Linux do módulo de computação, com serviços, atualização e recuperação.
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - Entrega: empacotamento, assinatura, listas de componentes, instalação e reversão.
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - Ferramentas de desenvolvimento: validadores, diagnóstico, análise de registos e apoios de laboratório.
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - Simuladores, vetores de conformidade e bancadas de ensaio para todo o ecossistema.
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - Bibliotecas cliente para programas que usam a API pública do SYNWAVE.
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - Encontra, instala e atualiza os repositórios SYNWAVE num computador, um projeto de cada vez, na linha de comandos ou numa janela em oito idiomas.

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 Licença

Consulte [LICENSE](LICENSE) (GPL-3.0-or-later).
