/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ClientConfig.hpp
    Module: client / src / config

    Dependencies:
    - GLM
    - C++20 Standard Library
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once
#include <string>
#include <glm/vec3.hpp>
namespace LegacyStrike {
struct ClientConfigData {
    float sensitivity{0.10f};
    bool reverseMouseY{false};
    bool rawMouse{true};
    bool vsync{true};
    float masterVolume{0.80f};
    float crosshairSize{1.0f};
    glm::vec3 crosshairColor{0.20f, 1.00f, 0.20f};
    std::string nickname{"D4NTE"};
};
class ClientConfig {
public:
    static std::string configPath();
    static bool load(ClientConfigData& data);
    static bool save(const ClientConfigData& data);
};
}
