#pragma once

#include "LegacyStrike/GoldSrcMdl.hpp"
#include "LegacyStrike/Map.hpp"
#include "LegacyStrike/Protocol.hpp"
#include <glm/vec3.hpp>
#include <string>
#include <vector>

namespace LegacyStrike {

class Renderer {
public:
    ~Renderer();

    bool loadGameModels();
    void begin3D(int width, int height, float fov, const glm::vec3& cameraPosition, float yaw, float pitch);
    void drawWorld(const Map& map);
    void drawPlayers(const ServerSnapshotPacket& snapshot, std::uint32_t localPlayerId) const;
    void drawViewWeapon(WeaponId weapon, bool firing, bool altFiring, bool reloading) const;
    void drawCrosshair(int width, int height) const;

    unsigned int loadBmpTexture(const std::string& path);
    void releaseTexture(unsigned int texture);
    void shutdown();

private:
    void ensureMapTextures(const Map& map);
    void clearMapTextures();
    void uploadMdlTextures(const GoldSrcMdl& model, std::vector<unsigned int>& ids);
    void clearMdlTextures(std::vector<unsigned int>& ids);
    void drawMdl(const GoldSrcMdl& model, const std::vector<unsigned int>& textureIds,
                 int sequence, float timeSeconds, float scale) const;
    static glm::vec3 fallbackColor(const std::string& name);
    static void drawCube(const glm::vec3& center, const glm::vec3& size, const glm::vec3& color);

    const Map* cachedMap_{nullptr};
    std::vector<unsigned int> mapTextureIds_;

    GoldSrcMdl arcticModel_;
    GoldSrcMdl gsg9Model_;
    GoldSrcMdl deagleViewModel_;
    GoldSrcMdl knifeViewModel_;
    std::vector<unsigned int> arcticTextures_;
    std::vector<unsigned int> gsg9Textures_;
    std::vector<unsigned int> deagleTextures_;
    std::vector<unsigned int> knifeTextures_;
};

} // namespace LegacyStrike
