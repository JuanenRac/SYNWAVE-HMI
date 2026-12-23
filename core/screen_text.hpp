// =============================================================================
// SYNWAVE - core/screen_text.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Every text of the screen in the eight languages. tools/make_fonts.py reads this file to choose the glyphs of the
// Japanese and Chinese fonts: run it after changing a text.
#pragma once

#include <array>
#include <cstddef>

namespace synwave::hmi {

enum class Text : std::size_t {
    subtitle,
    nav_home,
    nav_network,
    nav_server,
    nav_settings,
    nav_update,
    nav_about,
    st_unknown,
    st_standby,
    st_tx,
    st_muted,
    st_alarm,
    link_ok,
    link_none,
    src_usb,
    src_net,
    mute_btn,
    mute_question,
    yes,
    cancel,
    mute_pending,
    mute_confirmed,
    mute_unconfirmed,
    mute_failed,
    no_transmit,
    language,
    theme,
    brightness,
    wifi_search,
    wifi_searching,
    wifi_password,
    wifi_connect,
    wifi_forget,
    wifi_none,
    cable,
    server_url,
    token,
    token_saved,
    allow_http,
    data_source,
    save,
    bad_value,
    version,
    upd_github,
    upd_package,
    upd_check,
    upd_checking,
    upd_none,
    upd_available,
    upd_install,
    upd_question,
    upd_downloading,
    upd_ready,
    upd_failed,
    upd_receive,
    upd_waiting,
    upd_code,
    upd_off,
    about_board,
    about_link,
    code_none,
    code_set,
    code_change,
    code_enter,
    code_current,
    code_new,
    code_repeat,
    code_wrong,
    code_locked,
    code_mismatch,
    code_shape,
    upd_on_air,
    count
};

inline constexpr std::array<const char*, 8> kLanguages{"en", "es", "de", "fr", "it", "ja", "zh", "pt"};
inline constexpr std::array<const char*, 8> kLanguageNames{"English", "Español", "Deutsch", "Français", "Italiano", "日本語", "中文", "Português"};

struct TextRow {
    const char* key;
    std::array<const char*, 8> words;
};

inline constexpr std::array<TextRow, static_cast<std::size_t>(Text::count)> kTexts{{
    {"subtitle", {"Local panel", "Panel local", "Lokales Bedienfeld", "Panneau local", "Pannello locale", "ローカルパネル", "本地面板", "Painel local"}},
    {"nav_home", {"Status", "Estado", "Status", "État", "Stato", "状態", "状态", "Estado"}},
    {"nav_network", {"Network", "Red", "Netzwerk", "Réseau", "Rete", "ネットワーク", "网络", "Rede"}},
    {"nav_server", {"Server", "Servidor", "Server", "Serveur", "Server", "サーバー", "服务器", "Servidor"}},
    {"nav_settings", {"Settings", "Ajustes", "Einstellungen", "Réglages", "Impostazioni", "設定", "设置", "Definições"}},
    {"nav_update", {"Update", "Actualizar", "Update", "Mise à jour", "Aggiorna", "更新", "更新", "Atualizar"}},
    {"nav_about", {"About", "Acerca de", "Info", "À propos", "Informazioni", "情報", "关于", "Acerca"}},
    {"st_unknown", {"UNKNOWN", "DESCONOCIDO", "UNBEKANNT", "INCONNU", "SCONOSCIUTO", "不明", "未知", "DESCONHECIDO"}},
    {"st_standby", {"STANDBY", "EN ESPERA", "BEREITSCHAFT", "EN ATTENTE", "IN ATTESA", "待機", "待机", "EM ESPERA"}},
    {"st_tx", {"TRANSMITTING", "EMITIENDO", "SENDET", "ÉMISSION", "IN ONDA", "送信中", "发射中", "A EMITIR"}},
    {"st_muted", {"RF MUTED", "RF SILENCIADA", "HF STUMM", "RF COUPÉE", "RF SILENZIATA", "RF停止", "射频静默", "RF SILENCIADA"}},
    {"st_alarm", {"ALARM", "ALARMA", "ALARM", "ALARME", "ALLARME", "警報", "告警", "ALARME"}},
    {"link_ok", {"Connected", "Conectado", "Verbunden", "Connecté", "Connesso", "接続済み", "已连接", "Ligado"}},
    {"link_none", {"No data", "Sin datos", "Keine Daten", "Aucune donnée", "Nessun dato", "データなし", "无数据", "Sem dados"}},
    {"src_usb", {"USB link", "Enlace USB", "USB-Verbindung", "Liaison USB", "Collegamento USB", "USB接続", "USB连接", "Ligação USB"}},
    {"src_net", {"Network server", "Servidor de red", "Netzwerkserver", "Serveur réseau", "Server di rete", "ネットワークサーバー", "网络服务器", "Servidor de rede"}},
    {"mute_btn", {"Mute RF", "Silenciar RF", "HF stumm schalten", "Couper la RF", "Silenzia RF", "RFを停止", "静默射频", "Silenciar RF"}},
    {"mute_question", {"Ask the equipment to mute the RF?", "¿Pedir al equipo que silencie la RF?", "Gerät bitten, die HF stumm zu schalten?", "Demander à l'appareil de couper la RF ?", "Chiedere all'apparato di silenziare la RF?", "機器にRF停止を要求しますか？", "要求设备静默射频？", "Pedir ao equipamento que silencie a RF?"}},
    {"yes", {"Yes", "Sí", "Ja", "Oui", "Sì", "はい", "是", "Sim"}},
    {"cancel", {"Cancel", "Cancelar", "Abbrechen", "Annuler", "Annulla", "キャンセル", "取消", "Cancelar"}},
    {"mute_pending", {"Mute requested, waiting for confirmation", "Silencio pedido, esperando confirmación", "Stummschaltung angefragt, warte auf Bestätigung", "Coupure demandée, confirmation attendue", "Silenzio richiesto, in attesa di conferma", "停止を要求中、確認待ち", "已请求静默，等待确认", "Silêncio pedido, à espera de confirmação"}},
    {"mute_confirmed", {"RF silence confirmed", "Silencio de RF confirmado", "HF-Stille bestätigt", "Coupure RF confirmée", "Silenzio RF confermato", "RF停止を確認しました", "射频静默已确认", "Silêncio de RF confirmado"}},
    {"mute_unconfirmed", {"Not confirmed: use the physical button", "Sin confirmar: usa el botón físico", "Nicht bestätigt: Taster benutzen", "Non confirmée : bouton physique", "Non confermato: usa il pulsante fisico", "未確認：本体のボタンを使用", "未确认：请使用实体按钮", "Não confirmado: use o botão físico"}},
    {"mute_failed", {"Mute failed: use the physical button", "Fallo al silenciar: usa el botón físico", "Fehlgeschlagen: Taster benutzen", "Échec : bouton physique", "Non riuscito: usa il pulsante fisico", "停止に失敗：本体のボタンを使用", "静默失败：请使用实体按钮", "Falhou: use o botão físico"}},
    {"no_transmit", {"This panel never starts a transmission.", "Este panel nunca inicia una emisión.", "Dieses Bedienfeld startet nie eine Sendung.", "Ce panneau ne lance jamais d'émission.", "Questo pannello non avvia mai una trasmissione.", "このパネルは送信を開始しません。", "本面板从不启动发射。", "Este painel nunca inicia uma emissão."}},
    {"language", {"Language", "Idioma", "Sprache", "Langue", "Lingua", "言語", "语言", "Idioma"}},
    {"theme", {"Theme", "Tema", "Design", "Thème", "Tema", "テーマ", "主题", "Tema"}},
    {"brightness", {"Brightness", "Brillo", "Helligkeit", "Luminosité", "Luminosità", "明るさ", "亮度", "Brilho"}},
    {"wifi_search", {"Search networks", "Buscar redes", "Netze suchen", "Chercher des réseaux", "Cerca reti", "ネットワーク検索", "搜索网络", "Procurar redes"}},
    {"wifi_searching", {"Searching...", "Buscando...", "Suche läuft...", "Recherche...", "Ricerca...", "検索中...", "正在搜索...", "A procurar..."}},
    {"wifi_password", {"Password", "Contraseña", "Passwort", "Mot de passe", "Password", "パスワード", "密码", "Palavra-passe"}},
    {"wifi_connect", {"Connect", "Conectar", "Verbinden", "Connecter", "Connetti", "接続", "连接", "Ligar"}},
    {"wifi_forget", {"Forget network", "Olvidar red", "Netz vergessen", "Oublier le réseau", "Dimentica rete", "ネットワークを削除", "忘记网络", "Esquecer rede"}},
    {"wifi_none", {"No network saved", "Ninguna red guardada", "Kein Netz gespeichert", "Aucun réseau enregistré", "Nessuna rete salvata", "保存済みネットワークなし", "未保存网络", "Sem rede guardada"}},
    {"cable", {"Cable", "Cable", "Kabel", "Câble", "Cavo", "有線", "有线", "Cabo"}},
    {"server_url", {"Server address", "Dirección del servidor", "Serveradresse", "Adresse du serveur", "Indirizzo del server", "サーバーアドレス", "服务器地址", "Endereço do servidor"}},
    {"token", {"Access token", "Token de acceso", "Zugriffstoken", "Jeton d'accès", "Token di accesso", "アクセストークン", "访问令牌", "Token de acesso"}},
    {"token_saved", {"Token saved", "Token guardado", "Token gespeichert", "Jeton enregistré", "Token salvato", "トークン保存済み", "令牌已保存", "Token guardado"}},
    {"allow_http", {"Allow plain HTTP (not encrypted)", "Permitir HTTP sin cifrar", "Unverschlüsseltes HTTP erlauben", "Autoriser HTTP non chiffré", "Consenti HTTP non cifrato", "暗号化なしHTTPを許可", "允许未加密的HTTP", "Permitir HTTP sem cifra"}},
    {"data_source", {"Data source", "Origen de datos", "Datenquelle", "Source des données", "Origine dati", "データ元", "数据来源", "Origem dos dados"}},
    {"save", {"Save", "Guardar", "Speichern", "Enregistrer", "Salva", "保存", "保存", "Guardar"}},
    {"bad_value", {"That value is not valid", "Ese valor no es válido", "Dieser Wert ist ungültig", "Valeur non valide", "Valore non valido", "無効な値です", "无效的值", "Valor não válido"}},
    {"version", {"Version", "Versión", "Version", "Version", "Versione", "バージョン", "版本", "Versão"}},
    {"upd_github", {"Updates from GitHub", "Actualizaciones desde GitHub", "Updates von GitHub", "Mises à jour depuis GitHub", "Aggiornamenti da GitHub", "GitHubから更新", "从GitHub更新", "Atualizações do GitHub"}},
    {"upd_package", {"Updates from a package sent directly", "Actualizaciones por paquete directo", "Updates per direkt gesendetem Paket", "Mises à jour par paquet envoyé", "Aggiornamenti da pacchetto inviato", "直接送るパッケージで更新", "直接发送的更新包", "Atualizações por pacote direto"}},
    {"upd_check", {"Check now", "Comprobar ahora", "Jetzt prüfen", "Vérifier", "Controlla ora", "今すぐ確認", "立即检查", "Verificar agora"}},
    {"upd_checking", {"Checking...", "Comprobando...", "Prüfung läuft...", "Vérification...", "Controllo...", "確認中...", "正在检查...", "A verificar..."}},
    {"upd_none", {"Already up to date", "Ya está al día", "Bereits aktuell", "Déjà à jour", "Già aggiornato", "最新です", "已是最新", "Já atualizado"}},
    {"upd_available", {"New version", "Versión nueva", "Neue Version", "Nouvelle version", "Nuova versione", "新しいバージョン", "新版本", "Nova versão"}},
    {"upd_install", {"Install", "Instalar", "Installieren", "Installer", "Installa", "インストール", "安装", "Instalar"}},
    {"upd_question", {"Install and restart the screen?", "¿Instalar y reiniciar la pantalla?", "Installieren und Anzeige neu starten?", "Installer et redémarrer l'écran ?", "Installare e riavviare lo schermo?", "インストールして再起動しますか？", "安装并重启屏幕？", "Instalar e reiniciar o ecrã?"}},
    {"upd_downloading", {"Downloading", "Descargando", "Herunterladen", "Téléchargement", "Scaricamento", "ダウンロード中", "正在下载", "A descarregar"}},
    {"upd_ready", {"Checked and signed. Ready to install.", "Comprobada y firmada. Lista para instalar.", "Geprüft und signiert. Installationsbereit.", "Vérifiée et signée. Prête à installer.", "Controllata e firmata. Pronta.", "署名を確認しました。インストールできます。", "签名已验证，可以安装。", "Verificada e assinada. Pronta a instalar."}},
    {"upd_failed", {"Update refused", "Actualización rechazada", "Update abgelehnt", "Mise à jour refusée", "Aggiornamento rifiutato", "更新は拒否されました", "更新被拒绝", "Atualização recusada"}},
    {"upd_receive", {"Receive a package", "Recibir un paquete", "Paket empfangen", "Recevoir un paquet", "Ricevi un pacchetto", "パッケージを受信", "接收更新包", "Receber um pacote"}},
    {"upd_waiting", {"Waiting for the package", "Esperando el paquete", "Warte auf das Paket", "En attente du paquet", "In attesa del pacchetto", "パッケージを待っています", "正在等待更新包", "À espera do pacote"}},
    {"upd_code", {"Code", "Código", "Code", "Code", "Codice", "コード", "代码", "Código"}},
    {"upd_off", {"Switched off", "Desactivado", "Ausgeschaltet", "Désactivé", "Disattivato", "無効", "已关闭", "Desativado"}},
    {"about_board", {"Board", "Placa", "Platine", "Carte", "Scheda", "ボード", "主板", "Placa"}},
    {"about_link", {"Messages dropped", "Mensajes descartados", "Verworfene Nachrichten", "Messages rejetés", "Messaggi scartati", "破棄したメッセージ", "丢弃的消息", "Mensagens descartadas"}},
    {"code_none", {"Set a technician code to install", "Define un código de técnico para instalar", "Zum Installieren einen Technikercode festlegen", "Définissez un code technicien pour installer", "Imposta un codice tecnico per installare", "インストールには技術者コードの設定が必要です", "安装前请设置技术员代码", "Defina um código de técnico para instalar"}},
    {"code_set", {"Set technician code", "Definir código de técnico", "Technikercode festlegen", "Définir le code technicien", "Imposta codice tecnico", "技術者コードを設定", "设置技术员代码", "Definir código de técnico"}},
    {"code_change", {"Change technician code", "Cambiar código de técnico", "Technikercode ändern", "Changer le code technicien", "Cambia codice tecnico", "技術者コードを変更", "更改技术员代码", "Mudar código de técnico"}},
    {"code_enter", {"Technician code", "Código de técnico", "Technikercode", "Code technicien", "Codice tecnico", "技術者コード", "技术员代码", "Código de técnico"}},
    {"code_current", {"Current code", "Código actual", "Aktueller Code", "Code actuel", "Codice attuale", "現在のコード", "当前代码", "Código atual"}},
    {"code_new", {"New code (4 to 12 digits)", "Código nuevo (4 a 12 cifras)", "Neuer Code (4 bis 12 Ziffern)", "Nouveau code (4 à 12 chiffres)", "Nuovo codice (da 4 a 12 cifre)", "新しいコード（数字4～12桁）", "新代码（4至12位数字）", "Código novo (4 a 12 algarismos)"}},
    {"code_repeat", {"Repeat the new code", "Repite el código nuevo", "Neuen Code wiederholen", "Répétez le nouveau code", "Ripeti il nuovo codice", "新しいコードをもう一度", "再次输入新代码", "Repita o código novo"}},
    {"code_wrong", {"Wrong code", "Código incorrecto", "Falscher Code", "Code incorrect", "Codice errato", "コードが違います", "代码错误", "Código errado"}},
    {"code_locked", {"Too many tries. Wait and try again.", "Demasiados intentos. Espera y prueba otra vez.", "Zu viele Versuche. Bitte warten.", "Trop d'essais. Patientez.", "Troppi tentativi. Attendi.", "試行回数が多すぎます。しばらく待ってください。", "尝试次数过多，请稍后再试。", "Demasiadas tentativas. Aguarde."}},
    {"code_mismatch", {"The two codes differ", "Los dos códigos no coinciden", "Die beiden Codes sind verschieden", "Les deux codes diffèrent", "I due codici sono diversi", "2つのコードが一致しません", "两次代码不一致", "Os dois códigos não coincidem"}},
    {"code_shape", {"Use 4 to 12 digits", "Usa de 4 a 12 cifras", "4 bis 12 Ziffern verwenden", "Utilisez 4 à 12 chiffres", "Usa da 4 a 12 cifre", "数字4～12桁にしてください", "请使用4至12位数字", "Use 4 a 12 algarismos"}},
    {"upd_on_air", {"Not while transmitting", "No mientras se emite", "Nicht während der Sendung", "Pas pendant l'émission", "Non durante l'emissione", "送信中はできません", "发射时不可安装", "Não durante a emissão"}},
}};

// An unknown language reads as English.
constexpr const char* text(Text id, int language) {
    const std::size_t lang = language >= 0 && language < static_cast<int>(kLanguages.size()) ? static_cast<std::size_t>(language) : 0;
    return kTexts[static_cast<std::size_t>(id)].words[lang];
}

}  // namespace synwave::hmi
