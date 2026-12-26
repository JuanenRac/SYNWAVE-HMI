// =============================================================================
// SYNWAVE - core/phone_text.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The texts of the page of the paired phones in the eight languages (the order of core/screen_text.hpp).
// tools/make_fonts.py reads this file too: run it after changing a text.
#pragma once

#include <array>
#include <cstddef>

namespace synwave::hmi {

enum class PhoneText : std::size_t {
    title, question, access, pair, scan, stop, none, remove, remove_all, again, connected, no_wifi, view_only, full, not_saved, close, count
};

struct PhoneRow {
    const char* key;
    std::array<const char*, 8> words;
};

inline constexpr std::array<PhoneRow, static_cast<std::size_t>(PhoneText::count)> kPhoneTexts{{
    {"title", {"Phones", "Móviles", "Telefone", "Téléphones", "Telefoni", "スマートフォン", "手机", "Telemóveis"}},
    {"question", {"Open the page of the phones?", "¿Abrir la página de los móviles?", "Die Seite der Telefone öffnen?", "Ouvrir la page des téléphones ?", "Aprire la pagina dei telefoni?", "スマートフォンのページを開きますか？", "打开手机页面吗？", "Abrir a página dos telemóveis?"}},
    {"access", {"Phone access over Wi-Fi", "Acceso del móvil por Wi-Fi", "Telefonzugriff über WLAN", "Accès du téléphone par Wi-Fi", "Accesso del telefono via Wi-Fi", "Wi-Fiでのスマートフォン接続", "手机通过 Wi-Fi 访问", "Acesso do telemóvel por Wi-Fi"}},
    {"pair", {"Pair a phone", "Emparejar un móvil", "Telefon koppeln", "Associer un téléphone", "Associa un telefono", "スマートフォンをペアリング", "配对手机", "Emparelhar um telemóvel"}},
    {"scan", {"Scan with the phone. Anyone who sees this code can pair.", "Escanéelo con el móvil. Quien vea este código puede emparejar.", "Mit dem Telefon scannen. Wer diesen Code sieht, kann koppeln.", "Scannez avec le téléphone. Qui voit ce code peut s'associer.", "Scansiona con il telefono. Chi vede questo codice può associarsi.", "スマートフォンで読み取ってください。このコードを見た人はペアリングできます。", "用手机扫描。看到此代码的人都可以配对。", "Leia com o telemóvel. Quem vir este código pode emparelhar."}},
    {"stop", {"Stop pairing", "Dejar de emparejar", "Koppeln beenden", "Arrêter l'association", "Interrompi associazione", "ペアリングを終了", "停止配对", "Parar o emparelhamento"}},
    {"none", {"No phone paired", "Ningún móvil emparejado", "Kein Telefon gekoppelt", "Aucun téléphone associé", "Nessun telefono associato", "ペアリング済みの端末はありません", "没有已配对的手机", "Nenhum telemóvel emparelhado"}},
    {"remove", {"Remove", "Quitar", "Entfernen", "Retirer", "Rimuovi", "削除", "移除", "Remover"}},
    {"remove_all", {"Remove all", "Quitar todos", "Alle entfernen", "Tout retirer", "Rimuovi tutti", "すべて削除", "全部移除", "Remover todos"}},
    {"again", {"Touch again to remove", "Toque otra vez para quitar", "Zum Entfernen erneut tippen", "Touchez encore pour retirer", "Tocca ancora per rimuovere", "もう一度タッチで削除", "再次点击以移除", "Toque outra vez para remover"}},
    {"connected", {"connected", "conectado", "verbunden", "connecté", "connesso", "接続中", "已连接", "ligado"}},
    {"no_wifi", {"Connect the screen to a Wi-Fi network first.", "Conecte antes la pantalla a una red Wi-Fi.", "Zuerst den Bildschirm mit einem WLAN verbinden.", "Connectez d'abord l'écran à un réseau Wi-Fi.", "Collega prima lo schermo a una rete Wi-Fi.", "先に画面をWi-Fiに接続してください。", "请先将屏幕连接到 Wi-Fi 网络。", "Ligue primeiro o ecrã a uma rede Wi-Fi."}},
    {"view_only", {"Paired phones can only read and mute.", "Los móviles emparejados solo pueden ver y silenciar.", "Gekoppelte Telefone können nur lesen und stumm schalten.", "Les téléphones associés peuvent seulement lire et couper.", "I telefoni associati possono solo leggere e silenziare.", "ペアリング端末は閲覧とミュートのみできます。", "已配对的手机只能查看和静音。", "Os telemóveis emparelhados só podem ver e silenciar."}},
    {"full", {"No room for more phones: remove one.", "No caben más móviles: quite uno.", "Kein Platz für weitere Telefone: eines entfernen.", "Plus de place : retirez un téléphone.", "Non c'è posto: rimuovine uno.", "これ以上登録できません。1台削除してください。", "无法添加更多手机：请移除一部。", "Não há lugar para mais telemóveis: remova um."}},
    {"not_saved", {"The computer could not save the change.", "El equipo no pudo guardar el cambio.", "Der Rechner konnte die Änderung nicht speichern.", "L'ordinateur n'a pas pu enregistrer le changement.", "Il computer non ha potuto salvare la modifica.", "コンピューターが変更を保存できませんでした。", "计算机无法保存更改。", "O computador não conseguiu guardar a alteração."}},
    {"close", {"Close", "Cerrar", "Schließen", "Fermer", "Chiudi", "閉じる", "关闭", "Fechar"}},
}};

inline const char* phone_text(PhoneText word, int language) {
    return kPhoneTexts[static_cast<std::size_t>(word)].words[language >= 0 && language < 8 ? static_cast<std::size_t>(language) : 0];
}

}  // namespace synwave::hmi
