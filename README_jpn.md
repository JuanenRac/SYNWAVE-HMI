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
  <b>日本語</b> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

**ESP32-P4 タッチディスプレイ上の、装置のローカル操作卓です。**

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-D90429.svg" alt="GPL-3.0-or-later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-5E656E.svg" alt="Language: C++17">
  <img src="https://img.shields.io/badge/Version-0.1.1-D90429.svg" alt="Version: 0.1.1">
  <img src="https://img.shields.io/badge/Maturity-functional-0B0B0D.svg" alt="Maturity: functional">
</p>

---

**現状の正直な説明:** このリポジトリは初期段階です。ベンチの実機で確認できたのは次のことだけです。USB で 7 インチの ESP32-P4 ディスプレイに書き込むと、起動してページを表示し、応答します。背後に送信機、FPGA、RF ハードウェアはないため、画面の値はどれも測定値ではありません。実際の LED テープ用のドライバーもありません。

---

## 📋 概要

| | |
|---|---|
| バージョン | `0.1.1` |
| 成熟度 | 動作する段階 |
| 技術構成 | C++17, ESP-IDF 5.5 |
| 対象 | ESP32-P4 タッチディスプレイ |
| ライセンス | GPL-3.0-or-later |
| テスト | 37 (`ctest`) |

## 📡 これは何か

ESP32-P4 タッチディスプレイ上の、装置のローカル操作卓です。

SYNWAVE は、外部増幅器向けの小信号 RF 出力を持つデジタル FM（87-108 MHz）と DAB（174-230 MHz）の送信機・励振器のプロジェクトです。数値は設計目標であり、実測値ではありません。

## 🧩 アーキテクチャ

<p align="center">
  <img src="images/architecture.svg" alt="アーキテクチャ" width="100%">
</p>

既定では専用 USB 接続で演算モジュールとつながり、ネットワーク経由で SYNWAVE-SERVER を読むこともできます。安全要素ではありません。古い値は古いと表示し、ゼロや正常としては表示しません。

### 画面

- サインインしていなければ、画面でできるのはミュート、停止、表示だけです。PINでサインインした人は設定を変更でき、サーバーで許可されている場合に限り（出荷時は無効）、送信の準備をしてから、ボタンを長押しして送信します。RFは確認されて初めてミュートと表示されます。
- ネットワーク経由では、閲覧とミュートができるユーザーのトークンを使い、管理者のトークンは使いません。暗号化なしの HTTP は有効にしない限り拒否します。Wi-Fi のパスワードとトークンは暗号化されていないメモリに保存します。
- GitHub からの更新も、画面に送るパッケージからの更新も既定では無効です。人がインストールを押す必要があり、このプロジェクトの署名付きで現行より新しいイメージだけを受け付け、失敗時は元に戻します。
- ページ：状態、履歴、送信機、電力、RFアナライザー付きのFMとDAB、放送局、番組編成とRDSの通知付きの警報、装置の設定、ネットワーク、セットアップアシスタント付きのシステム、更新、設定。サーバーを表示するページは、報告されない項目をそのように示し、何も補いません。インストール、再起動、設定の初期化、平文HTTPの有効化には技術者コードと確認が必要です。

`docs/PANEL.md`

## 🔧 現時点の内容

7 インチの ESP32-P4 ディスプレイ（1024 x 600）用ファームウェアで、状態、送信機、音声、DAB、RDS、警報、ネットワーク、システム、更新、設定の画面、5 つのテーマ、8 言語を備えます。ホストでテスト済みの C++ コアには、鮮度の規則、前面 LED の制御（シミュレーター付き）、演算モジュールとの USB リンク（`USB_PROTOCOL.md`）があります。CI でビルドし、画面はシミュレーターが描画します。実機で確認できたのは、USB でディスプレイに書き込むと画面に表示され、応答することだけです。それ以外は実機で確認しておらず、実際の LED ストリップ用ドライバーもまだありません。

画面からは RDS 設定、出力レベルとそのスケジュール、DAB+ の多重も変更でき、変更の種類ごとに設定画面のスイッチがあります。設定の権限を持つ利用者が必要で（PIN のセッションにはありません）、ライセンス上限を超えるレベルはサーバーが拒否します。ホスト上のテストとシミュレーターでのみ試しています。DAB の多重のネットワーク入出力と、局の外部エンコーダーもここから設定できます。出力ページには 8 つの FM 出力と 4 つの DAB 出力（シミュレーション）が表示され、技術者コードと確認のうえで個別に切り替えます。

データがないときは理由を表示します（Wi-Fi、アドレス、経路、ルーター、名前、証明書、トークン、またはサーバー自体）。レベルメーターは dBFS のセグメント式ステレオメーターでピークを保持し、サーバーの高速レベル配信を使います。データがなければ消灯し、模擬値はその旨が表示されます。RDS ページには 4 つの編集プロファイルがあり、EDI 受信とそのスイッチ、RF アナライザーの校正プロファイル、サーバーのプログラムも表示します。ホストテストとシミュレーター画像のみです。

放送局のウィンドウでは、各局のエンコーダーを導入済みのものから選び、今どれが符号化しているかを表示します。局の言語は ETSI TS 101 756 の表全体からラテン文字で選びます。送信機ページはサーバーの事前確認を条件ごとに表示します（読み取り専用）。緊急警報（EWS）のページは画面上にあり、出荷時はオフです。必要な経路は SYNWAVE-SERVER にあります（シミュレーションのみ）。稼働中のサーバーに対して試したことはありません。

起動時には SYNWAVE のアニメーションロゴと、各手順が終わるごとにだけ進む進捗バーを表示します。メニューは 5 つのボタン（状態、信号、RF、警報、保守）で、状態ページには円形メーターがあり、信号ページは信号経路の図、情報ページにはロゴのバッジがあります。FM だけ、または DAB だけのページは、工場で決めた装置のプロファイルと有効になっている機能に従います。USB ケーブルでは、前面 LED とロック時間の設定をコンピューターから受け取り、LED が表示するはずの内容を報告します。

## 📸 スクリーンショット

このリポジトリの画面シミュレーター（`tests/screens`、ワークフロー `Screen pictures (simulator)`）が描いたものです。実際のインターフェースのコードを、作成したデータを使ってコンピューター上で実行しています。パネルの写真ではありません。基板上の画面を写したものではありません。

<p align="center">
  <img src="docs/screenshots/screen-status.png" alt="状態画面と RF ミュート要求" width="70%">
  <br>
  <sub>状態画面と RF ミュート要求</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-mute-question.png" alt="要求を送る前の確認" width="70%">
  <br>
  <sub>要求を送る前の確認</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-muted.png" alt="RF ミュート（確認済み）" width="70%">
  <br>
  <sub>RF ミュート（確認済み）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-signal.png" alt="信号：入力から2つの出力までの流れ" width="70%">
  <br>
  <sub>信号：入力から2つの出力までの流れ</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-audio.png" alt="音声経路の各ポイントの試聴とメーター" width="70%">
  <br>
  <sub>音声経路の各ポイントの試聴とメーター</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-processor.png" alt="オーディオプロセッサー（FM と DAB は別々）" width="70%">
  <br>
  <sub>オーディオプロセッサー（FM と DAB は別々）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-clock.png" alt="時計：タイムゾーンと時刻の取得元" width="70%">
  <br>
  <sub>時計：タイムゾーンと時刻の取得元</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-memory-card.png" alt="メモリーカードへの設定の保存" width="70%">
  <br>
  <sub>メモリーカードへの設定の保存</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-transmitter.png" alt="送信機" width="70%">
  <br>
  <sub>送信機</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-arm.png" alt="準備済み、まだミュート：長押しで送信" width="70%">
  <br>
  <sub>準備済み、まだミュート：長押しで送信</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-history.png" alt="測定値の履歴" width="70%">
  <br>
  <sub>測定値の履歴</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power.png" alt="パワーアンプ：個体ごとの全測定値" width="70%">
  <br>
  <sub>パワーアンプ：個体ごとの全測定値</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-power-psu.png" alt="電源と消費電力" width="70%">
  <br>
  <sub>電源と消費電力</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm.png" alt="FM：信号" width="70%">
  <br>
  <sub>FM：信号</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-audio.png" alt="FM：音声入力" width="70%">
  <br>
  <sub>FM：音声入力</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-fm-rds.png" alt="FM：送出中の RDS" width="70%">
  <br>
  <sub>FM：送出中の RDS</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab.png" alt="DAB マルチプレックス" width="70%">
  <br>
  <sub>DAB マルチプレックス</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-services.png" alt="DAB：サービス" width="70%">
  <br>
  <sub>DAB：サービス</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-dab-outputs.png" alt="DAB：ETI、EDI、TIST 出力" width="70%">
  <br>
  <sub>DAB：ETI、EDI、TIST 出力</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-reception.png" alt="DAB：EDI 受信とそのスイッチ" width="70%">
  <br>
  <sub>DAB：EDI 受信とそのスイッチ</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-stations.png" alt="局と音声入力" width="70%">
  <br>
  <sub>局と音声入力</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-outputs.png" alt="すべての出力（切り替えは確認あり）" width="70%">
  <br>
  <sub>すべての出力（切り替えは確認あり）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-rds-name.png" alt="RDS プロファイルと局名" width="70%">
  <br>
  <sub>RDS プロファイルと局名</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-level.png" alt="出力レベル（免許上限内）" width="70%">
  <br>
  <sub>出力レベル（免許上限内）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-sign-in.png" alt="ユーザー名と PIN でサインイン" width="70%">
  <br>
  <sub>ユーザー名と PIN でサインイン</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms.png" alt="警報と履歴" width="70%">
  <br>
  <sub>警報と履歴</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-alarms-orders.png" alt="サインインして確認と解除" width="70%">
  <br>
  <sub>サインインして確認と解除</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-analyzer.png" alt="RFアナライザー（シミュレーション）" width="70%">
  <br>
  <sub>RFアナライザー（シミュレーション）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-rds.png" alt="装置設定（RDS グループ）" width="70%">
  <br>
  <sub>装置設定（RDS グループ）</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-equipment-question.png" alt="直前の変更を戻す前の確認" width="70%">
  <br>
  <sub>直前の変更を戻す前の確認</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-network.png" alt="ネットワーク" width="70%">
  <br>
  <sub>ネットワーク</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-server.png" alt="データの取得元とサーバー" width="70%">
  <br>
  <sub>データの取得元とサーバー</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-system.png" alt="システムと保護された操作" width="70%">
  <br>
  <sub>システムと保護された操作</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-protected-code.png" alt="保護された操作の前の技術者コード" width="70%">
  <br>
  <sub>保護された操作の前の技術者コード</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-settings.png" alt="言語、テーマ、明るさ" width="70%">
  <br>
  <sub>言語、テーマ、明るさ</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-update.png" alt="更新" width="70%">
  <br>
  <sub>更新</sub>
</p>

<p align="center">
  <img src="docs/screenshots/screen-status-silver.png" alt="Silver テーマの状態画面" width="70%">
  <br>
  <sub>Silver テーマの状態画面</sub>
</p>

## 📊 プロジェクトの状況

| 項目 | 状態 |
|---|---|
| 構成、テスト、CI | 🟡 |
| 機能 | 🟡 |
| 実機での検証 | 🟡 |

🟡 着手済み、💡 予定、🔴 未実施。

## 📂 リポジトリ構成

```text
SYNWAVE-HMI/
├── .github/
│       # ワークフローとテンプレート
├── core/
│       # PC でテストするコア
├── docs/
│       # ドキュメントと図の元データ
├── images/
│       # バナー、アイコン、図
├── main/
│       # ファームウェア本体
├── tests/
│       # テスト
├── tools/
│       # ツールと検証スクリプト
├── README.md, README_deu.md, README_fra.md, README_ita.md
│   README_jpn.md, README_por.md, README_spa.md, README_zho.md
│       # この文書の 8 言語版
├── CODE_OF_CONDUCT.md, CONTRIBUTING.md, SECURITY.md
│   SUPPORT.md
│       # 貢献、行動規範、セキュリティ、サポート
├── .gitattributes, .gitignore
│       # Git の設定
├── CMakeLists.txt, sdkconfig.defaults
│       # ビルド設定
├── build-test.bat, build-test.sh, build.bat, build.sh
│   test.bat, test.sh
│       # ビルド・テスト・実行用スクリプト
├── CHANGELOG.md
│       # 変更履歴
├── LICENSE
│       # ライセンス本文
└── synwave.project.json
        # プロジェクトマニフェスト
```

<p align="center">
  <img src="images/repository-structure.svg" alt="リポジトリ構成" width="100%">
</p>

## 🚀 はじめに

リポジトリを検査してから、ビルドとテストを行います。ビルドは GitHub Actions でも実行されます。

```bash
python tools/synwave_ci_validate.py
cmake -S tests -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## 🛡️ 安全

既定では何も送信しません。アームは設定とは別の操作で、独立したハードウェアの RF 禁止が最終決定権を持ちます。古い値や欠けた値は不明であり、正常とは扱いません。多くの国で送信には免許が必要です。

## 🔗 関連リポジトリ

**SYNWAVE** は独立したリポジトリで構成されています。それぞれに固有のバージョン、テスト、README があります。全体は次のとおりです。

* **[SYNWAVE-CORE](https://github.com/JuanenRac/SYNWAVE-CORE)** - SYNWAVE の共通モデル。他のリポジトリが土台にする契約と定義です。
* **[SYNWAVE-DOCS](https://github.com/JuanenRac/SYNWAVE-DOCS)** - SYNWAVE の公開ドキュメントと、ブランド画像と全リポジトリの README を生成するツールです。
* **[SYNWAVE-SERVER](https://github.com/JuanenRac/SYNWAVE-SERVER)** - SYNWAVE のサーバー。API、状態、オーケストレーションについてクライアントが接続する唯一の窓口です。
* **[SYNWAVE-STUDIO](https://github.com/JuanenRac/SYNWAVE-STUDIO)** - コンピューターから SYNWAVE を設定・操作する Web アプリケーションです。
* **SYNWAVE-HMI** (このリポジトリ) - ESP32-P4 タッチディスプレイ上の、装置のローカル操作卓です。
* **[SYNWAVE-HMI-NETWORK](https://github.com/JuanenRac/SYNWAVE-HMI-NETWORK)** - 作業台や壁に置く独立型の操作パネルです。10.1 インチの ESP32-P4 タッチスクリーンが単独で動作し、Ethernet または Wi-Fi でサーバーに接続します。
* **[SYNWAVE-ANDROID](https://github.com/JuanenRac/SYNWAVE-ANDROID)** - スマートフォンやタブレットから SYNWAVE を監視・操作する Android アプリです。
* **[SYNWAVE-IOS](https://github.com/JuanenRac/SYNWAVE-IOS)** - SYNWAVE を監視・操作する iPhone アプリです。Android 版を移植したものです。
* **[SYNWAVE-WATCH-ANDROID](https://github.com/JuanenRac/SYNWAVE-WATCH-ANDROID)** - 手首でアラートと簡単な状態を確認する Wear OS アプリです。
* **[SYNWAVE-MEDIA](https://github.com/JuanenRac/SYNWAVE-MEDIA)** - メディアの取り込み。符号化の前段となる入力、バッファ、リサンプリング、メタデータを担当します。
* **[SYNWAVE-ENCODER](https://github.com/JuanenRac/SYNWAVE-ENCODER)** - プロジェクトで独自開発する SYNWAVE の符号化エンジンです。
* **[SYNWAVE-MUX](https://github.com/JuanenRac/SYNWAVE-MUX)** - 放送方式ごとの多重化を担当します。対象は FM と DAB です。
* **[SYNWAVE-BROADCAST](https://github.com/JuanenRac/SYNWAVE-BROADCAST)** - 放送サービスの編成と調整。プロファイル、継続性、切り替えを扱います。
* **[SYNWAVE-CONTROL](https://github.com/JuanenRac/SYNWAVE-CONTROL)** - サービスとハードウェアの境界。抽象化、ドライバー、監視を担当します。
* **[SYNWAVE-FPGA](https://github.com/JuanenRac/SYNWAVE-FPGA)** - FPGA 設計。信号経路のリアルタイム部分とハードウェア保護を担当します。
* **[SYNWAVE-RF](https://github.com/JuanenRac/SYNWAVE-RF)** - RF 制御。プロファイル、送信許可、校正データ、テレメトリを扱います。
* **[SYNWAVE-RF-ANALYZER](https://github.com/JuanenRac/SYNWAVE-RF-ANALYZER)** - 出力信号から結合して取り出したサンプルの取得と測定を担当します。
* **[SYNWAVE-HARDWARE](https://github.com/JuanenRac/SYNWAVE-HARDWARE)** - キャリア基板の設計ファイル。変換器、クロック、小信号 RF、インターロックを含みます。
* **[SYNWAVE-PA](https://github.com/JuanenRac/SYNWAVE-PA)** - FM と DAB を分けた電力増幅段と、そのフィルター・冷却の設計です。
* **[SYNWAVE-POWER](https://github.com/JuanenRac/SYNWAVE-POWER)** - 電源、直流配電、保護、電源投入順序の設計です。
* **[SYNWAVE-FIRMWARE](https://github.com/JuanenRac/SYNWAVE-FIRMWARE)** - モジュール内のコントローラー用ファームウェアです。増幅段、電源、補助監視を対象とします。
* **[SYNWAVE-OS](https://github.com/JuanenRac/SYNWAVE-OS)** - 演算モジュール用の Linux イメージ。サービス、更新、復旧を含みます。
* **[SYNWAVE-INFRA](https://github.com/JuanenRac/SYNWAVE-INFRA)** - 配布まわり。パッケージ化、署名、構成部品一覧、展開、切り戻しを担当します。
* **[SYNWAVE-TOOLS](https://github.com/JuanenRac/SYNWAVE-TOOLS)** - 開発ツール。検証、診断、ログ解析、実験室向けの補助を提供します。
* **[SYNWAVE-TEST](https://github.com/JuanenRac/SYNWAVE-TEST)** - エコシステム全体向けのシミュレーター、適合性テストベクトル、試験ベンチです。
* **[SYNWAVE-SDK](https://github.com/JuanenRac/SYNWAVE-SDK)** - SYNWAVE の公開 API を使うプログラム向けのクライアントライブラリです。
* **[SYNWAVE-UPDATER](https://github.com/JuanenRac/SYNWAVE-UPDATER)** - コンピューター上の SYNWAVE リポジトリを、コマンドラインまたは 8 言語のウィンドウから、1 プロジェクトずつ検出・インストール・更新します。

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📄 ライセンス

詳細は [LICENSE](LICENSE) (GPL-3.0-or-later).
