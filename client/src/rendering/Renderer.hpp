/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Renderer.hpp
    Module: client / src / rendering

    Dependencies:
    - OpenGL
    - GLFW
    - GLM
    - Dear ImGui
    - LegacyStrike Engine
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include "LegacyStrike/GoldSrcMdl.hpp"
#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Protocol.hpp"
#include "effects/EffectsSystem.hpp"
#include "game/WeaponTypes.hpp"

#include <glm/vec3.hpp>
#include <string>
#include <vector>

namespace LegacyStrike {

class Renderer {
public:
    ~Renderer();

    bool loadGameModels();
    void begin3D(int width, int height, float fov, const glm::vec3& cameraPosition, float yaw, float pitch);
    void finish3D();
    void setGraphicsEffects(bool ssao, bool bloom, bool fxaa, bool shadows);
    void drawWorld(const Map& map, bool flashlight = false);
    void drawPlayers(const ServerSnapshotPacket& snapshot, std::uint32_t localPlayerId, bool includeLocalPlayer) const;
    void drawEffects(const EffectsSystem& effects) const;
    void drawViewWeapon(WeaponId weapon, const ViewModelPlayback& playback, bool leftHand) const;
    void drawCrosshair(int width, int height, WeaponId weapon, float spreadDegrees, float sizeScale, const glm::vec3& color) const;
    void drawFlashlightOverlay(int width, int height, bool enabled) const;

    [[nodiscard]] float viewModelActionDuration(WeaponId weapon, ViewModelAction action) const;

    unsigned int loadBmpTexture(const std::string& path);
    void releaseTexture(unsigned int texture);
    void shutdown();

private:
    void ensureMapTextures(const Map& map);
    void ensureWorldDisplayList(const Map& map);
    void drawSkybox(const Map& map) const;
    void clearMapTextures();
    void clearWorldDisplayList();
    void uploadMdlTextures(const GoldSrcMdl& model, std::vector<unsigned int>& ids);
    void clearMdlTextures(std::vector<unsigned int>& ids);
    void drawMdl(const GoldSrcMdl& model, const std::vector<unsigned int>& textureIds,
                 int sequence, float timeSeconds, float scale) const;
    [[nodiscard]] int viewModelSequence(WeaponId weapon, ViewModelAction action) const;
    static glm::vec3 fallbackColor(const std::string& name);
    static void drawCube(const glm::vec3& center, const glm::vec3& size, const glm::vec3& color);

    const Map* cachedMap_{nullptr};
    std::vector<unsigned int> mapTextureIds_;
    unsigned int worldDisplayList_{0};
    glm::vec3 cameraPosition_{0.0f};
    float cameraYaw_{0.0f};
    float cameraPitch_{0.0f};

    GoldSrcMdl arcticModel_;
    GoldSrcMdl gsg9Model_;
    GoldSrcMdl deagleViewModel_;
    GoldSrcMdl deaglePlayerModel_;
    GoldSrcMdl ak47ViewModel_;
    GoldSrcMdl ak47PlayerModel_;
    GoldSrcMdl ak47WorldModel_;
    GoldSrcMdl knifeViewModel_;
    GoldSrcMdl knifePlayerModel_;
    std::vector<unsigned int> arcticTextures_;
    std::vector<unsigned int> gsg9Textures_;
    std::vector<unsigned int> deagleTextures_;
    std::vector<unsigned int> deaglePlayerTextures_;
    std::vector<unsigned int> ak47Textures_;
    std::vector<unsigned int> ak47PlayerTextures_;
    std::vector<unsigned int> ak47WorldTextures_;
    std::vector<unsigned int> knifeTextures_;
    std::vector<unsigned int> knifePlayerTextures_;
};

} 
