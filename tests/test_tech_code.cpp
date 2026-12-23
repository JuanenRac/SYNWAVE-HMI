// =============================================================================
// SYNWAVE - tests/test_tech_code.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Host tests of the technician code: what it accepts, the limit of tries, what outlives a restart and the single use of
// a right code. Every code here is made up for the test.
#include <cstdio>

#include "tech_code.hpp"

using namespace synwave::hmi;

static int failures = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static const std::array<std::uint8_t, 16> kSalt{1, 2, 3, 4, 5, 6, 7, 8};
static const CodeLimits kLimits{3, 1000};

static void shape_of_a_code() {
    CHECK(valid_code("0000"));
    CHECK(valid_code("123456789012"));
    CHECK(!valid_code("123"));
    CHECK(!valid_code("1234567890123"));
    CHECK(!valid_code("12a4"));
    CHECK(!valid_code(""));
}

static void without_a_code_nothing_is_allowed() {
    CodeGate gate(CodeRecord{}, kLimits, 0);
    CHECK(!gate.is_set());
    CHECK(gate.unlock("0000", 0) == CodeResult::NotSet);
    CHECK(!gate.take(0));
    CHECK(gate.define("", "12", kSalt, 0) == CodeResult::Invalid);
    CHECK(!gate.changed());
    CHECK(gate.define("", "4321", kSalt, 0) == CodeResult::Ok);
    CHECK(gate.changed());
    CHECK(!gate.changed());
    CHECK(gate.is_set());
    CHECK(!gate.take(0));  // setting a code authorises nothing
}

static void a_right_code_allows_one_installation_soon() {
    CodeGate gate(CodeRecord{}, kLimits, 0);
    gate.define("", "4321", kSalt, 0);
    CHECK(gate.unlock("4321", 10) == CodeResult::Ok);
    CHECK(gate.take(20));
    CHECK(!gate.take(20));
    CHECK(gate.unlock("4321", 10) == CodeResult::Ok);
    CHECK(!gate.take(10 + kCodeAllowsMs));
}

static void wrong_tries_lock_and_the_count_outlives_a_restart() {
    CodeGate gate(CodeRecord{}, kLimits, 0);
    gate.define("", "4321", kSalt, 0);
    CHECK(gate.unlock("1111", 0) == CodeResult::Wrong);
    CHECK(gate.unlock("junk", 0) == CodeResult::Wrong);
    CHECK(gate.unlock("2222", 0) == CodeResult::Locked);
    CHECK(gate.unlock("4321", 999) == CodeResult::Locked);
    CHECK(!gate.take(999));

    CodeGate restarted(gate.record(), kLimits, 5000);
    CHECK(restarted.unlock("4321", 5999) == CodeResult::Locked);
    CHECK(restarted.unlock("4321", 6000) == CodeResult::Ok);
    CHECK(restarted.record().failures == 0);
}

static void changing_the_code_needs_the_current_one() {
    CodeGate gate(CodeRecord{}, kLimits, 0);
    gate.define("", "4321", kSalt, 0);
    CHECK(gate.define("", "8765", kSalt, 0) == CodeResult::Wrong);
    CHECK(gate.define("4321", "8765", kSalt, 0) == CodeResult::Ok);
    CHECK(gate.unlock("4321", 0) == CodeResult::Wrong);
    CHECK(gate.unlock("8765", 0) == CodeResult::Ok);
}

static void the_code_is_not_kept() {
    CHECK(code_hash("4321", kSalt) != code_hash("4322", kSalt));
    CHECK(code_hash("4321", kSalt) != code_hash("4321", {9}));
}

int main() {
    shape_of_a_code();
    without_a_code_nothing_is_allowed();
    a_right_code_allows_one_installation_soon();
    wrong_tries_lock_and_the_count_outlives_a_restart();
    changing_the_code_needs_the_current_one();
    the_code_is_not_kept();
    if (failures != 0) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("test_tech_code: all passed\n");
    return 0;
}
