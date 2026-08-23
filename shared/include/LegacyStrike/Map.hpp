/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Map.hpp
    Module: shared / include / LegacyStrike

    Dependencies:
    - GLM
    - LegacyStrike Shared Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <string>
#include <vector>

namespace LegacyStrike {

struct MapBox {
    glm::vec3 center{0.0f};
    glm::vec3 size{1.0f};
    glm::vec3 color{0.45f};
};

struct SpawnPoint {
    glm::vec3 position{0.0f}; 
    int team{0};             
};

struct MapVertex {
    glm::vec3 position{0.0f};
    glm::vec2 uv{0.0f};
};

struct MapSurface {
    std::vector<MapVertex> vertices;
    int textureIndex{-1};
    std::string textureName;
    bool sky{false};
    float light{1.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
};

struct RaycastHit {
    bool hit{false};
    float distance{0.0f};
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
};

struct MapTexture {
    std::string name;
    int width{0};
    int height{0};
    bool embedded{false};
    bool procedural{false};
    std::vector<std::uint8_t> rgba;
};

class Map {
public:
    bool load(const std::string& path);

    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] const std::string& sourcePath() const { return sourcePath_; }
    [[nodiscard]] const std::vector<MapBox>& boxes() const { return boxes_; }
    [[nodiscard]] const std::vector<SpawnPoint>& spawns() const { return spawns_; }
    [[nodiscard]] const std::vector<MapSurface>& surfaces() const { return surfaces_; }
    [[nodiscard]] const std::vector<MapTexture>& textures() const { return textures_; }
    [[nodiscard]] const std::string& skyName() const { return skyName_; }
    [[nodiscard]] const std::string& wadList() const { return wadList_; }
    [[nodiscard]] glm::vec3 spawnFor(std::size_t playerIndex, int team = 0) const;

    [[nodiscard]] bool isBsp() const { return bspLoaded_; }
    [[nodiscard]] float bspScale() const { return bspScale_; }

    
    
    [[nodiscard]] bool isPlayerSolid(const glm::vec3& feetPosition) const;
    [[nodiscard]] bool isGrounded(const glm::vec3& feetPosition, float probe = 0.06f) const;
    [[nodiscard]] glm::vec3 tracePlayerMove(const glm::vec3& startFeet, const glm::vec3& endFeet) const;
    [[nodiscard]] float raycastWorld(const glm::vec3& origin, const glm::vec3& direction, float maxDistance = 250.0f) const;
    [[nodiscard]] RaycastHit raycastWorldDetailed(const glm::vec3& origin, const glm::vec3& direction, float maxDistance = 250.0f) const;

private:
    struct BspPlane {
        glm::vec3 normal{0.0f};
        float dist{0.0f};
    };

    struct BspClipNode {
        int plane{0};
        std::int16_t children[2]{};
    };

    struct BspStaticHull {
        int headNode{-1};
    };

    bool loadLegacyMap(const std::string& path);
    bool loadBsp30(const std::string& path);
    int hullPointContents(const glm::vec3& sourceOrigin, int headNode) const;
    glm::vec3 engineFeetToSourceOrigin(const glm::vec3& feetPosition) const;
    static glm::vec3 sourceToEngine(const glm::vec3& source, float scale);
    static glm::vec3 engineToSource(const glm::vec3& engine, float scale);

    std::string name_{"Training Yard"};
    std::string sourcePath_;
    std::vector<MapBox> boxes_;
    std::vector<SpawnPoint> spawns_;
    std::vector<MapSurface> surfaces_;
    std::vector<MapTexture> textures_;
    std::string skyName_{"default"};
    std::string wadList_;

    bool bspLoaded_{false};
    
    
    float bspScale_{1.0f / 34.0f};
    std::vector<BspPlane> bspPlanes_;
    std::vector<BspClipNode> bspClipNodes_;
    int bspPlayerHullHeadNode_{-1};
    std::vector<BspStaticHull> bspStaticSolidHulls_;
};

std::string assetPath(const std::string& relative);

} 
