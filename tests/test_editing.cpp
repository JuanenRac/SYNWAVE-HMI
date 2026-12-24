// =============================================================================
// SYNWAVE - tests/test_editing.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the screen changes of RDS and of the level: the documents of the server, one change and the bodies sent back.
#include <cstdio>
#include <string>

#include "editing.hpp"
#include "server_client.hpp"
#include "settings.hpp"

using namespace synwave::hmi;

namespace {

int g_failed = 0;

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);        \
            ++g_failed;                                                       \
        }                                                                     \
    } while (false)

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

void values_are_written_back() {
    const char* body = R"({"a":[1,2.5,87.6,-6,true,false,null,"q\"\\"],"b":{"c":0.03}})";
    const auto doc = json::parse(body);
    CHECK(doc.has_value());
    const std::string out = json::write(*doc);
    CHECK(out == body);
    CHECK(json::parse(json::write(edit::number(1234567890123.0)))->number == 1234567890123.0);
}

void typed_numbers() {
    CHECK(edit::typed_number("-6") == -6.0);
    CHECK(edit::typed_number("-6,5") == -6.5);
    CHECK(!edit::typed_number(""));
    CHECK(!edit::typed_number("six"));
    CHECK(!edit::typed_number("1.2.3"));
    CHECK(edit::plain(-6.0) == "-6");
    CHECK(edit::plain(2.5, 1) == "2.5");
}

void rds_round_trip() {
    const char* body = R"({"status":"ok","data":{"revision":4,"effective":{"ps":"ONE","radiotext":"two"},"active":{"preset":"Night"},
"encoder_connected":false,"unsupported":["ps_modes"],"settings":{"enabled":false,"pi":"","ps":"ONE","af":[87.6],"switches":{"sources":false},
"presets":[{"name":"Night","settings":{}}],"ps_frames":[]}}})";
    const edit::RdsDoc doc = edit::parse_rds(body);
    CHECK(doc.loaded);
    CHECK(doc.revision == 4);
    CHECK(doc.on_ps == "ONE");
    CHECK(doc.preset == "Night");
    CHECK(doc.cannot_send("ps_modes"));
    CHECK(!doc.cannot_send("rt_messages"));
    CHECK(doc.preset_names().size() == 1);
    CHECK(edit::switched(doc.settings, "sources", true) == false);
    CHECK(edit::switched(doc.settings, "af", true) == true);

    edit::Value settings = doc.settings;
    edit::set(edit::child(settings, "switches", edit::Kind::Object), "sources", edit::boolean(true));
    edit::set(settings, "ps", edit::text("NEW"));
    const std::string literal = json::write(settings);
    CHECK(has(literal, "\"sources\":true"));
    CHECK(has(literal, "\"ps\":\"NEW\""));
    CHECK(has(literal, "\"af\":[87.6]"));
    const std::string sent = edit::body_of({edit::Target::Rds, 4, literal}, "id-1", "maria", "2030-01-02T10:00:00Z");
    CHECK(json::parse(sent).has_value());
    CHECK(has(sent, "\"action\":\"rds.settings\""));
    CHECK(has(sent, "\"base_revision\":4"));
    CHECK(std::string(edit::path_of(edit::Target::Rds)) == "/api/v1/rds/settings");
    CHECK(!edit::parse_rds("{}").loaded);
}

void sources_keep_their_passwords() {
    const char* body = R"({"status":"ok","data":{"revision":2,"sources":[
{"id":"a","type":"http","enabled":true,"url":"https://a.example","username":"u","has_password":true,"status":"ok","age_s":3,"shown":{"ps":"A","radiotext":"B"}},
{"id":"b","type":"mqtt","enabled":false,"url":"mqtts://b.example","username":"","has_password":false,"status":"off","error":"x"}]}})";
    const edit::SourcesDoc doc = edit::parse_sources(body);
    CHECK(doc.loaded);
    CHECK(doc.rows.size() == 2);
    CHECK(edit::sources_writable(doc));
    const std::string literal = json::write(doc.sources);
    CHECK(!has(literal, "status"));
    CHECK(!has(literal, "shown"));
    CHECK(!has(literal, "has_password"));
    CHECK(has(literal, "\"password\":\"\""));
    CHECK(json::parse(edit::body_of({edit::Target::Sources, 2, literal}, "i", "a", "")).has_value());
    // a password the server would drop: nothing is sent from the screen
    const edit::SourcesDoc bare = edit::parse_sources(
        R"({"status":"ok","data":{"revision":1,"sources":[{"id":"c","type":"mqtt","username":"","has_password":true}]}})");
    CHECK(!edit::sources_writable(bare));
}

void level_and_slots() {
    const edit::LevelDoc doc = edit::parse_level(
        R"({"status":"ok","data":{"revision":3,"level_db":-6,"configured_level_db":-3,"max_level_db":-1,"on_air":false,"simulated":true,
"clock":{"local":"2030-01-02 10:15","time_zone":"UTC"},"timetable":{"enabled":false,"week":[],"dates":[]}}})");
    CHECK(doc.loaded);
    CHECK(doc.limit == -1.0);
    CHECK(doc.local_now == "2030-01-02T10:15");
    edit::Slot slot;
    slot.value = "-6,5";
    slot.days = 0x41;  // Monday and Sunday
    edit::Value table = doc.timetable;
    edit::put_slot(table, slot, 0, true);
    CHECK(json::write(table) ==
          R"({"enabled":false,"week":[{"enabled":true,"level_db":-6.5,"from":"08:00","to":"20:00","priority":0,"days":[1,7]}],"dates":[]})");
    const edit::Slot back = edit::slot_of(edit::list(table, "week")[0], false, true);
    CHECK(back.days == 0x41);
    CHECK(back.value == "-6.5");
    slot.dated = true;
    slot.date = "2030-12-25";
    slot.value = "Night";
    edit::put_slot(table, slot, 9, false);
    CHECK(has(json::write(table), R"("preset":"Night","from":"08:00","to":"20:00","priority":0,"date":"2030-12-25")"));
    edit::remove_item(table, "week", 0);
    CHECK(edit::list(table, "week").empty());
    CHECK(edit::body_of({edit::Target::Level, 3, "{}"}, "i", "a", "") == R"({"base_revision":3,"timetable":{}})");
}

void refusals() {
    CHECK(edit::parse_answer(R"({"status":"ok","data":{}})").done);
    CHECK(edit::parse_answer("").why == edit::Why::NoAnswer);
    CHECK(edit::parse_answer(R"({"status":"error","error":{"code":"STALE_REVISION"}})").why == edit::Why::Stale);
    CHECK(edit::parse_answer(R"({"status":"error","error":{"code":"PERMISSION_DENIED"}})").why == edit::Why::NotAllowed);
    const edit::Answer above = edit::parse_answer(
        R"({"status":"error","error":{"code":"INVALID_STATE","details":{"reason":"above_licensed_limit","licensed_limit_db":-3}}})");
    CHECK(above.why == edit::Why::AboveLimit);
    CHECK(above.limit == -3.0);
    const edit::Answer slot = edit::parse_answer(
        R"({"status":"error","error":{"code":"INVALID_SCHEMA","details":{"problems":[{"field":"week[0].level_db","problem":"must not be above the licensed limit of -3 dB"}]}}})");
    CHECK(slot.why == edit::Why::AboveLimit);
    CHECK(has(slot.detail, "week[0].level_db"));
}

void who_may_and_what_is_switched_on() {
    const Identity person = parse_identity(
        R"({"status":"ok","data":{"actor":"a","permissions":["read","programme"],"equipment_settings":true}})");
    CHECK(person.may_configure);  // the settings of the equipment
    CHECK(!person.may_change);    // nothing else that needs the permission to configure
    const Identity engineer = parse_identity(R"({"status":"ok","data":{"actor":"a","permissions":["read","configure"]}})");
    CHECK(engineer.may_change);
    Settings s;
    for (int i = 0; i < kEditings; ++i) {
        const Editing what = static_cast<Editing>(i);
        CHECK(editing(s, what));
        set_editing(s, what, false);
        CHECK(!editing(s, what));
    }
    CHECK(editing_of("fm.1.rds_ps") == Editing::Rds);
    CHECK(editing_of("dab.2.level_db") == Editing::Level);
    CHECK(editing_of("system.history_days") == Editing::Equipment);
}

}  // namespace

int main() {
    values_are_written_back();
    typed_numbers();
    rds_round_trip();
    sources_keep_their_passwords();
    level_and_slots();
    refusals();
    who_may_and_what_is_switched_on();
    std::printf(g_failed == 0 ? "editing: all passed\n" : "editing: %d failed\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
