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
  <b>简体中文</b> |
  <a href="README_por.md">Português</a>
</p>

**设备的本地控制台，运行在 ESP32-P4 触摸屏上。**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.1-D90429.svg" alt="Version: 0.1.1">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**真实状态:** 本仓库处于初期阶段。在测试台上，真实硬件上只确认过这一点：通过 USB 写入 7 英寸 ESP32-P4 屏幕后，它能启动、显示页面并作出响应。其后没有发射机、FPGA 或射频硬件，因此屏幕上的任何数值都不是实测值，也还没有真实 LED 灯带的驱动。

---

## 📋 概览

| | |
|---|---|
| 版本 | `0.1.1` |
| 成熟度 | 可用 |
| 技术栈 | C++17, ESP-IDF 5.5 |
| 目标环境 | ESP32-P4 触摸屏 |
| 许可证 | GPL-3.0-or-later |
| 测试 | 37 (`ctest`) |

## 📡 项目简介

设备的本地控制台，运行在 ESP32-P4 触摸屏上。

SYNWAVE 是一个数字 FM（87-108 MHz）与 DAB（174-230 MHz）发射机/激励器项目，提供用于外部功放的低电平射频输出。以上为设计目标，并非实测数据。

## 🧩 架构

<p align="center">
  <img src="images/architecture.svg" alt="架构" width="100%">
</p>

默认通过专用 USB 链路连接计算模块，也可经网络读取 SYNWAVE-SERVER。它不是安全部件：过期数据会标记为过期，绝不显示为零或正常。

### 屏幕界面

- 未登录时，屏幕只能静音、停止和查看。使用PIN登录的人员可以更改设置；仅当服务器允许时（出厂默认关闭），才能布防，然后按住按钮发射。只有得到确认后，射频才显示为已静音。
- 经网络连接时使用可读取和静音的用户令牌，绝不使用管理员令牌；未开启时拒绝明文 HTTP。Wi-Fi 密码和令牌保存在未加密的存储中。
- 从 GitHub 或从发送到屏幕的软件包更新，两种方式默认都关闭，需要有人按下安装，且只接受本项目带签名的更新版本镜像，并可回滚。
- 页面包括：状态、历史记录、发射机、功率、带射频分析仪的FM和DAB、电台、带节目表与RDS提示的告警、设备设置、网络、带设置向导的系统、更新和屏幕设置。显示服务器数据的页面会说明未报告的内容，绝不补造。安装、重启、恢复设置和启用明文HTTP需要技术员代码和确认。

`docs/PANEL.md`

## 🔧 当前内容

用于 7 英寸 ESP32-P4 屏幕（1024 x 600）的固件，包含状态、发射机、音频、DAB、RDS、告警、网络、系统、更新和设置页面，五种主题和八种语言；经过主机测试的 C++ 核心包含时效规则、前面板 LED 控制（带模拟器）以及与计算模块的 USB 链路（`USB_PROTOCOL.md`）。固件在 CI 中编译，界面由模拟器绘制：在实际硬件上只确认过一点：通过 USB 写入屏幕后，屏幕能够显示并响应；其余内容尚未在屏幕上验证，也还没有真实 LED 灯带的驱动。

屏幕上还可以修改 RDS 设置、输出电平及其时间表和 DAB+ 复用，每类修改在设置中都有自己的开关。需要有配置权限的人员（PIN 会话没有该权限），超过许可上限的电平会被服务器拒绝。仅用主机测试和模拟器试验过。DAB 复用的网络输入输出和电台的外部编码器也可在屏幕上设置。输出页面显示 8 路 FM 和 4 路 DAB 输出（模拟），输入技术员代码并确认后可逐一开关。

没有数据时，屏幕会说明原因（Wi-Fi、地址、路由、路由器、名称、证书、令牌或服务器本身）。电平表是以 dBFS 为单位的分段立体声表，带峰值保持，使用服务器的快速电平流；没有数据时保持熄灭，模拟电平会加标记。RDS 页面有四种编辑配置，屏幕还显示 EDI 接收及其开关、射频分析仪的校准配置和服务器的程序。仅经过主机测试和模拟器图片验证。

电台窗口可在已安装的编码器中为每个电台选择编码器，并显示当前由谁编码；电台语言从 ETSI TS 101 756 的完整表格中选择，以拉丁字母显示。发射机页面逐项显示服务器的发射前检查，只读。屏幕上画有紧急预警（EWS）页面，出厂时关闭；它请求的接口已由 SYNWAVE-SERVER 提供（仅仿真），但从未对运行中的服务器试验过。

启动时屏幕显示 SYNWAVE 动画标志和进度条，进度条只在每个步骤完成后前进。菜单为五个按钮（状态、信号、射频、告警、维护），状态页面带环形仪表，信号页面是信号路径示意图，关于页面以徽章形式显示标志。仅属于 FM 或仅属于 DAB 的页面，依据出厂时固定的设备配置以及已开启的功能来显示。通过 USB 线，屏幕从计算机接收前面板 LED 和锁屏时间设置，并报告其 LED 应显示的内容。

## 📸 屏幕截图

由本仓库的屏幕模拟器（`tests/screens`，工作流 `Screen pictures (simulator)`）绘制：在计算机上用虚构数据运行真实的界面代码。它们不是面板的照片；并非电路板上屏幕的实拍。

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="状态页面及射频静音请求" width="70%">
  <br>
  <sub>状态页面及射频静音请求</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="发送请求前的确认" width="70%">
  <br>
  <sub>发送请求前的确认</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="射频已静音并确认" width="70%">
  <br>
  <sub>射频已静音并确认</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="信号：从输入到两路输出的链路" width="70%">
  <br>
  <sub>信号：从输入到两路输出的链路</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="音频通路各点的监听和电平表" width="70%">
  <br>
  <sub>音频通路各点的监听和电平表</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="音频处理器，FM 与 DAB 分开" width="70%">
  <br>
  <sub>音频处理器，FM 与 DAB 分开</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="时钟：时区和时间来源" width="70%">
  <br>
  <sub>时钟：时区和时间来源</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="存储卡上的设置" width="70%">
  <br>
  <sub>存储卡上的设置</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="发射机" width="70%">
  <br>
  <sub>发射机</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="已布防仍静默：按住发射" width="70%">
  <br>
  <sub>已布防仍静默：按住发射</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="读数历史" width="70%">
  <br>
  <sub>读数历史</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="功率放大器：按实例列出全部读数" width="70%">
  <br>
  <sub>功率放大器：按实例列出全部读数</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="电源与功耗" width="70%">
  <br>
  <sub>电源与功耗</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM：信号" width="70%">
  <br>
  <sub>FM：信号</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM：音频输入" width="70%">
  <br>
  <sub>FM：音频输入</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM：播出中的 RDS" width="70%">
  <br>
  <sub>FM：播出中的 RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="DAB 复用" width="70%">
  <br>
  <sub>DAB 复用</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB：业务" width="70%">
  <br>
  <sub>DAB：业务</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB：ETI、EDI 和 TIST 输出" width="70%">
  <br>
  <sub>DAB：ETI、EDI 和 TIST 输出</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB：EDI 接收及其开关" width="70%">
  <br>
  <sub>DAB：EDI 接收及其开关</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="电台及其音频输入" width="70%">
  <br>
  <sub>电台及其音频输入</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="全部输出，切换前需确认" width="70%">
  <br>
  <sub>全部输出，切换前需确认</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="RDS 配置与电台名称" width="70%">
  <br>
  <sub>RDS 配置与电台名称</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="输出电平（不超过许可上限）" width="70%">
  <br>
  <sub>输出电平（不超过许可上限）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="使用用户名和 PIN 登录" width="70%">
  <br>
  <sub>使用用户名和 PIN 登录</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="告警与历史" width="70%">
  <br>
  <sub>告警与历史</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="登录后确认与清除" width="70%">
  <br>
  <sub>登录后确认与清除</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="射频分析仪（模拟）" width="70%">
  <br>
  <sub>射频分析仪（模拟）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="设备设置：RDS 组" width="70%">
  <br>
  <sub>设备设置：RDS 组</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="撤销上次更改前的确认" width="70%">
  <br>
  <sub>撤销上次更改前的确认</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="网络" width="70%">
  <br>
  <sub>网络</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="数据来源与服务器" width="70%">
  <br>
  <sub>数据来源与服务器</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="系统页面与受保护操作" width="70%">
  <br>
  <sub>系统页面与受保护操作</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="受保护操作前的技术员代码" width="70%">
  <br>
  <sub>受保护操作前的技术员代码</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="语言、主题和亮度" width="70%">
  <br>
  <sub>语言、主题和亮度</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="更新" width="70%">
  <br>
  <sub>更新</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Silver 主题下的状态页面" width="70%">
  <br>
  <sub>Silver 主题下的状态页面</sub>
</p>

## 📊 项目状态

| 项目 | 状态 |
|---|---|
| 结构、测试与 CI | 🟡 |
| 功能 | 🟡 |
| 实体硬件验证 | 🟡 |

🟡 已开始，💡 计划中，🔴 未进行。

## 📂 仓库结构

```text
SYNWAVE-HMI/
├── .github/
│       # 工作流与模板
├── core/
│       # 主机测试内核
├── docs/
│       # 文档与插图来源
├── images/
│       # 横幅、图标和插图
├── main/
│       # 固件应用
├── tests/
│       # 测试
├── tools/
│       # 仓库工具与校验器
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # 本文档的八种语言版本
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # 贡献、行为准则、安全与支持
├── .gitattributes, .gitignore
│       # Git 设置
├── CMakeLists.txt, sdkconfig.defaults
│       # 构建配置
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # 构建、测试和运行脚本
├── CHANGELOG.md
│       # 变更记录
├── LICENSE
│       # 许可证全文
└── synwave.project.json
        # 项目清单
```

<p align="center">
  <img src="images/repository-structure.svg" alt="仓库结构" width="100%">
</p>

## 🚀 快速开始

先校验仓库，再构建和测试。构建也会在 GitHub Actions 中运行。

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ 安全

默认不发射任何信号。解除保险与配置相互独立，独立的硬件射频禁止具有最终决定权；过期或缺失的数据视为未知，绝不视为正常。在大多数国家，发射需要许可证。

## 🔗 相关仓库

**SYNWAVE** 由相互独立的仓库组成。每个仓库有自己的版本、测试和 README，完整列表如下：

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - SYNWAVE 的共享模型：其他仓库所依赖的契约和定义。
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - SYNWAVE 的公开文档，以及绘制品牌图形并生成所有仓库 README 的工具。
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - SYNWAVE 的服务器：客户端获取 API、状态和编排功能的唯一入口。
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - 用于在电脑上配置和操作 SYNWAVE 的 Web 应用。
* **SYNWAVE-HMI** (本仓库) - 设备的本地控制台，运行在 ESP32-P4 触摸屏上。
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - 用于工作台或墙面的独立面板：10.1 英寸 ESP32-P4 触摸屏，可单独运行，通过以太网或 Wi-Fi 连接服务器。
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - 用手机或平板监控和控制 SYNWAVE 的 Android 应用。
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - 用于监控和控制 SYNWAVE 的 iPhone 应用，移植自 Android 版。
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - 在手腕上查看警报和简要状态的 Wear OS 应用。
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - 媒体接入：编码之前的信号源、缓冲、重采样和元数据。
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - SYNWAVE 项目自主开发的编码引擎。
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - 按广播标准进行复用，面向 FM 和 DAB。
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - 播出业务的排期与协调：配置档、连续性和故障切换。
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - 服务与硬件之间的边界：抽象层、驱动和监督。
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - FPGA 设计：信号通路的实时部分及其硬件保护。
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - 射频控制：配置档、发射许可、校准数据和遥测。
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - 对从输出信号耦合出的采样进行采集和测量。
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - 载板设计文件：转换器、时钟、低电平射频和联锁。
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - FM 与 DAB 独立功放级及其滤波和散热的设计。
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - 电源、直流配电、保护和上电时序的设计。
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - 模块内控制器的固件：功放模块、电源和辅助监督器。
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - 计算模块的 Linux 镜像，包含服务、更新和恢复功能。
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - 交付：打包、签名、组件清单、部署和回滚。
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - 开发工具：校验器、诊断、日志分析和实验室辅助工具。
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - 面向整个生态系统的模拟器、一致性向量和测试台。
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - 供调用 SYNWAVE 公共 API 的程序使用的客户端库。
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - 在计算机上逐个查找、安装和更新 SYNWAVE 仓库，可使用命令行或支持八种语言的窗口。

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 许可证

参见 [LICENSE](LICENSE) (GPL-3.0-or-later).
