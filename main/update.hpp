// =============================================================================
// SYNWAVE - main/update.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// Updates of the program of the screen, from the newest GitHub release or from a package sent to it, checked as
// core/update_trust.hpp says. Both are off until a person switches them on, and nothing is installed by itself.
#pragma once

#include <string>

namespace synwave::hmi::update {

enum class Phase { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed, Waiting };

struct Status {
    Phase phase = Phase::Idle;
    std::string version;
    std::string reason;
    int percent = 0;
    std::string code;  // to be given with a package
};

Status status();
void check();     // asks GitHub; blocks
void install();   // downloads (GitHub) or takes the received package, then restarts; blocks
void receive(bool open);  // opens or closes the port 8480 that takes a package
void switches(bool github, bool package);
// Call often: closes the door for packages after ten minutes.
void tick();
// Accepts the running program: without this an update is rolled back at the next start.
void confirm_running();

}  // namespace synwave::hmi::update
