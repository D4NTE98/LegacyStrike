/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: main.cpp
    Module: client / src

    Dependencies:
    - ENet
    - LegacyStrike Client Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "app/GameClient.hpp"

#include <enet/enet.h>
#include <iostream>

int main() {
    if (enet_initialize() != 0) {
        std::cerr << "Failed to initialize ENet.\n";
        return 1;
    }

    LegacyStrike::GameClient game;
    if (!game.initialize()) {
        enet_deinitialize();
        return 1;
    }

    game.run();
    game.shutdown();
    enet_deinitialize();
    return 0;
}
