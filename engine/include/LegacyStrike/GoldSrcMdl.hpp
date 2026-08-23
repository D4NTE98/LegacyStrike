/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GoldSrcMdl.hpp
    Module: engine / include / LegacyStrike

    Dependencies:
    - GLM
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

struct MdlTexture {
    std::string name;
    int width{0};
    int height{0};
    bool masked{false};
    std::vector<std::uint8_t> rgba;
};

struct MdlDrawVertex {
    glm::vec3 position{0.0f}; 
    glm::vec2 uv{0.0f};
    std::uint8_t bone{0};
};

struct MdlMesh {
    int textureIndex{-1};
    std::vector<MdlDrawVertex> triangles; 
};

struct MdlSequenceInfo {
    std::string label;
    float fps{1.0f};
    int frames{1};
    bool looping{false};
};

struct MdlBoneMatrix {
    float m[3][4]{};

    [[nodiscard]] glm::vec3 transformPoint(const glm::vec3& v) const {
        return glm::vec3(
            m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3],
            m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3],
            m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3]
        );
    }
};

class GoldSrcMdl {
public:
    bool load(const std::string& path);

    [[nodiscard]] bool loaded() const { return loaded_; }
    [[nodiscard]] const std::string& path() const { return path_; }
    [[nodiscard]] const std::string& modelName() const { return modelName_; }
    [[nodiscard]] const std::vector<MdlTexture>& textures() const { return textures_; }
    [[nodiscard]] const std::vector<MdlMesh>& meshes() const { return meshes_; }
    [[nodiscard]] const std::vector<MdlSequenceInfo>& sequences() const { return sequenceInfos_; }
    [[nodiscard]] int sequenceIndex(const std::string& label) const;
    [[nodiscard]] float sequenceDuration(int sequence) const;
    [[nodiscard]] std::vector<MdlBoneMatrix> samplePose(int sequence, float timeSeconds) const;

private:
    struct Bone {
        int parent{-1};
        int controller[6]{};
        float value[6]{};
        float scale[6]{};
    };

    struct Sequence {
        MdlSequenceInfo info;
        int motionType{0};
        int motionBone{0};
        int numBlends{1};
        int animIndex{0};
        int sequenceGroup{0};
    };

    std::string path_;
    std::string modelName_;
    bool loaded_{false};
    std::vector<std::uint8_t> data_;
    std::vector<Bone> bones_;
    std::vector<MdlTexture> textures_;
    std::vector<MdlMesh> meshes_;
    std::vector<Sequence> sequencesInternal_;
    std::vector<MdlSequenceInfo> sequenceInfos_;
};

} 
