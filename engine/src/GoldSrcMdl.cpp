/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GoldSrcMdl.cpp
    Module: engine / src

    Dependencies:
    - GLM
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "LegacyStrike/GoldSrcMdl.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>

namespace LegacyStrike {
namespace {

constexpr std::int32_t kStudioVersion = 10;
constexpr std::int32_t kStudioId = 0x54534449; 
constexpr int kStudioLooping = 0x0001;
constexpr int kStudioX = 0x0001;
constexpr int kStudioY = 0x0002;
constexpr int kStudioZ = 0x0004;
constexpr int kTextureMasked = 0x0040;

#pragma pack(push, 1)
struct StudioHeader {
    std::int32_t id;
    std::int32_t version;
    char name[64];
    std::int32_t length;
    float eyePosition[3];
    float min[3];
    float max[3];
    float bbMin[3];
    float bbMax[3];
    std::int32_t flags;
    std::int32_t numBones;
    std::int32_t boneIndex;
    std::int32_t numBoneControllers;
    std::int32_t boneControllerIndex;
    std::int32_t numHitboxes;
    std::int32_t hitboxIndex;
    std::int32_t numSeq;
    std::int32_t seqIndex;
    std::int32_t numSeqGroups;
    std::int32_t seqGroupIndex;
    std::int32_t numTextures;
    std::int32_t textureIndex;
    std::int32_t textureDataIndex;
    std::int32_t numSkinRef;
    std::int32_t numSkinFamilies;
    std::int32_t skinIndex;
    std::int32_t numBodyParts;
    std::int32_t bodyPartIndex;
    std::int32_t numAttachments;
    std::int32_t attachmentIndex;
    std::int32_t soundTable;
    std::int32_t soundIndex;
    std::int32_t soundGroups;
    std::int32_t soundGroupIndex;
    std::int32_t numTransitions;
    std::int32_t transitionIndex;
};

struct StudioBone {
    char name[32];
    std::int32_t parent;
    std::int32_t flags;
    std::int32_t controller[6];
    float value[6];
    float scale[6];
};

struct StudioSeqDesc {
    char label[32];
    float fps;
    std::int32_t flags;
    std::int32_t activity;
    std::int32_t actWeight;
    std::int32_t numEvents;
    std::int32_t eventIndex;
    std::int32_t numFrames;
    std::int32_t numPivots;
    std::int32_t pivotIndex;
    std::int32_t motionType;
    std::int32_t motionBone;
    float linearMovement[3];
    std::int32_t autoMovePosIndex;
    std::int32_t autoMoveAngleIndex;
    float bbMin[3];
    float bbMax[3];
    std::int32_t numBlends;
    std::int32_t animIndex;
    std::int32_t blendType[2];
    float blendStart[2];
    float blendEnd[2];
    std::int32_t blendParent;
    std::int32_t seqGroup;
    std::int32_t entryNode;
    std::int32_t exitNode;
    std::int32_t nodeFlags;
    std::int32_t nextSeq;
};

struct StudioTexture {
    char name[64];
    std::int32_t flags;
    std::int32_t width;
    std::int32_t height;
    std::int32_t index;
};

struct StudioBodyPart {
    char name[64];
    std::int32_t numModels;
    std::int32_t base;
    std::int32_t modelIndex;
};

struct StudioModel {
    char name[64];
    std::int32_t type;
    float boundingRadius;
    std::int32_t numMeshes;
    std::int32_t meshIndex;
    std::int32_t numVerts;
    std::int32_t vertInfoIndex;
    std::int32_t vertIndex;
    std::int32_t numNorms;
    std::int32_t normInfoIndex;
    std::int32_t normIndex;
    std::int32_t numGroups;
    std::int32_t groupIndex;
};

struct StudioMesh {
    std::int32_t numTris;
    std::int32_t triIndex;
    std::int32_t skinRef;
    std::int32_t numNorms;
    std::int32_t normIndex;
};

struct StudioAnim { std::uint16_t offset[6]; };
union StudioAnimValue {
    struct { std::uint8_t valid; std::uint8_t total; } num;
    std::int16_t value;
};
#pragma pack(pop)

static_assert(sizeof(StudioHeader) == 244);
static_assert(sizeof(StudioBone) == 112);
static_assert(sizeof(StudioSeqDesc) == 176);
static_assert(sizeof(StudioTexture) == 80);
static_assert(sizeof(StudioBodyPart) == 76);
static_assert(sizeof(StudioModel) == 112);
static_assert(sizeof(StudioMesh) == 20);
static_assert(sizeof(StudioAnim) == 12);
static_assert(sizeof(StudioAnimValue) == 2);

struct Quat { float x{}, y{}, z{}, w{1.0f}; };

std::string zeroString(const char* text, std::size_t max) {
    std::size_t n = 0;
    while (n < max && text[n] != '\0') ++n;
    return std::string(text, n);
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        if (c >= 'A' && c <= 'Z') return static_cast<char>(c - 'A' + 'a');
        return static_cast<char>(c);
    });
    return s;
}

template <typename T>
const T* ptrAt(const std::vector<std::uint8_t>& data, std::size_t offset, std::size_t count = 1) {
    if (offset > data.size()) return nullptr;
    if (count > (data.size() - offset) / sizeof(T)) return nullptr;
    return reinterpret_cast<const T*>(data.data() + offset);
}

Quat angleQuaternion(const float a[3]) {
    
    const float sr = std::sin(a[0] * 0.5f);
    const float cr = std::cos(a[0] * 0.5f);
    const float sp = std::sin(a[1] * 0.5f);
    const float cp = std::cos(a[1] * 0.5f);
    const float sy = std::sin(a[2] * 0.5f);
    const float cy = std::cos(a[2] * 0.5f);

    Quat q;
    q.x = sr * cp * cy - cr * sp * sy;
    q.y = cr * sp * cy + sr * cp * sy;
    q.z = cr * cp * sy - sr * sp * cy;
    q.w = cr * cp * cy + sr * sp * sy;
    return q;
}

Quat normalizeQuat(Quat q) {
    const float len = std::sqrt(q.x*q.x + q.y*q.y + q.z*q.z + q.w*q.w);
    if (len <= 0.000001f) return {};
    q.x /= len; q.y /= len; q.z /= len; q.w /= len;
    return q;
}

Quat slerp(Quat a, Quat b, float t) {
    a = normalizeQuat(a);
    b = normalizeQuat(b);
    float dot = a.x*b.x + a.y*b.y + a.z*b.z + a.w*b.w;
    if (dot < 0.0f) {
        dot = -dot;
        b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
    }
    if (dot > 0.9995f) {
        Quat q{a.x + t*(b.x-a.x), a.y + t*(b.y-a.y), a.z + t*(b.z-a.z), a.w + t*(b.w-a.w)};
        return normalizeQuat(q);
    }
    const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
    const float theta = theta0 * t;
    const float sinTheta = std::sin(theta);
    const float sinTheta0 = std::sin(theta0);
    const float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
    const float s1 = sinTheta / sinTheta0;
    return {s0*a.x + s1*b.x, s0*a.y + s1*b.y, s0*a.z + s1*b.z, s0*a.w + s1*b.w};
}

MdlBoneMatrix matrixFromQuatPos(const Quat& qIn, const float pos[3]) {
    const Quat q = normalizeQuat(qIn);
    MdlBoneMatrix m{};
    m.m[0][0] = 1.0f - 2.0f*q.y*q.y - 2.0f*q.z*q.z;
    m.m[0][1] = 2.0f*q.x*q.y - 2.0f*q.z*q.w;
    m.m[0][2] = 2.0f*q.x*q.z + 2.0f*q.y*q.w;
    m.m[1][0] = 2.0f*q.x*q.y + 2.0f*q.z*q.w;
    m.m[1][1] = 1.0f - 2.0f*q.x*q.x - 2.0f*q.z*q.z;
    m.m[1][2] = 2.0f*q.y*q.z - 2.0f*q.x*q.w;
    m.m[2][0] = 2.0f*q.x*q.z - 2.0f*q.y*q.w;
    m.m[2][1] = 2.0f*q.y*q.z + 2.0f*q.x*q.w;
    m.m[2][2] = 1.0f - 2.0f*q.x*q.x - 2.0f*q.y*q.y;
    m.m[0][3] = pos[0]; m.m[1][3] = pos[1]; m.m[2][3] = pos[2];
    return m;
}

MdlBoneMatrix concat(const MdlBoneMatrix& a, const MdlBoneMatrix& b) {
    MdlBoneMatrix out{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out.m[i][j] = a.m[i][0]*b.m[0][j] + a.m[i][1]*b.m[1][j] + a.m[i][2]*b.m[2][j];
        }
        out.m[i][3] = a.m[i][0]*b.m[0][3] + a.m[i][1]*b.m[1][3] + a.m[i][2]*b.m[2][3] + a.m[i][3];
    }
    return out;
}

bool decodeAnimComponent(const std::vector<std::uint8_t>& data, const StudioAnim* anim, int component, int frame, float s, float& first, float& second) {
    if (!anim || component < 0 || component >= 6 || anim->offset[component] == 0) return false;
    const auto baseOffset = reinterpret_cast<const std::uint8_t*>(anim) - data.data();
    std::size_t valueOffset = baseOffset + anim->offset[component];
    const StudioAnimValue* values = ptrAt<StudioAnimValue>(data, valueOffset);
    if (!values) return false;

    int k = frame;
    int guard = 0;
    while (guard++ < 4096) {
        if (values->num.total == 0) return false;
        if (values->num.total < values->num.valid) k = 0;
        if (values->num.total > k) break;
        k -= values->num.total;
        valueOffset += static_cast<std::size_t>(values->num.valid + 1u) * sizeof(StudioAnimValue);
        values = ptrAt<StudioAnimValue>(data, valueOffset);
        if (!values) return false;
    }

    const int valid = values->num.valid;
    const int total = values->num.total;
    auto valueAt = [&](int index, std::int16_t& out) -> bool {
        if (index < 0) return false;
        const auto* p = ptrAt<StudioAnimValue>(data, valueOffset + static_cast<std::size_t>(index) * sizeof(StudioAnimValue));
        if (!p) return false;
        out = p->value;
        return true;
    };

    std::int16_t a = 0, b = 0;
    if (valid > k) {
        if (!valueAt(k + 1, a)) return false;
        if (valid > k + 1) {
            if (!valueAt(k + 2, b)) b = a;
        } else if (total > k + 1) {
            b = a;
        } else {
            if (!valueAt(valid + 2, b)) b = a;
        }
    } else {
        if (!valueAt(valid, a)) return false;
        if (total > k + 1) b = a;
        else if (!valueAt(valid + 2, b)) b = a;
    }

    first = static_cast<float>(a);
    second = static_cast<float>(b);
    (void)s;
    return true;
}

} 

bool GoldSrcMdl::load(const std::string& path) {
    loaded_ = false;
    path_ = path;
    modelName_.clear();
    data_.clear();
    bones_.clear();
    textures_.clear();
    meshes_.clear();
    sequencesInternal_.clear();
    sequenceInfos_.clear();

    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const auto end = in.tellg();
    if (end < static_cast<std::streamoff>(sizeof(StudioHeader))) return false;
    in.seekg(0, std::ios::beg);
    data_.resize(static_cast<std::size_t>(end));
    in.read(reinterpret_cast<char*>(data_.data()), static_cast<std::streamsize>(data_.size()));
    if (!in) return false;

    const StudioHeader* header = ptrAt<StudioHeader>(data_, 0);
    if (!header || header->id != kStudioId || header->version != kStudioVersion) return false;
    if (header->length > 0 && static_cast<std::size_t>(header->length) > data_.size()) return false;
    if (header->numBones < 0 || header->numBones > 256 || header->numSeq < 0 || header->numSeq > 4096
        || header->numTextures < 0 || header->numTextures > 1024 || header->numBodyParts < 0 || header->numBodyParts > 128) return false;

    modelName_ = zeroString(header->name, sizeof(header->name));

    const StudioBone* studioBones = ptrAt<StudioBone>(data_, static_cast<std::size_t>(header->boneIndex), static_cast<std::size_t>(header->numBones));
    if (header->numBones > 0 && !studioBones) return false;
    bones_.resize(static_cast<std::size_t>(header->numBones));
    for (int i = 0; i < header->numBones; ++i) {
        auto& out = bones_[static_cast<std::size_t>(i)];
        out.parent = studioBones[i].parent;
        std::memcpy(out.controller, studioBones[i].controller, sizeof(out.controller));
        std::memcpy(out.value, studioBones[i].value, sizeof(out.value));
        std::memcpy(out.scale, studioBones[i].scale, sizeof(out.scale));
    }

    const StudioSeqDesc* seqs = ptrAt<StudioSeqDesc>(data_, static_cast<std::size_t>(header->seqIndex), static_cast<std::size_t>(header->numSeq));
    if (header->numSeq > 0 && !seqs) return false;
    sequencesInternal_.reserve(static_cast<std::size_t>(header->numSeq));
    sequenceInfos_.reserve(static_cast<std::size_t>(header->numSeq));
    for (int i = 0; i < header->numSeq; ++i) {
        Sequence seq;
        seq.info.label = zeroString(seqs[i].label, sizeof(seqs[i].label));
        seq.info.fps = (std::max)(0.01f, seqs[i].fps);
        seq.info.frames = (std::max)(1, seqs[i].numFrames);
        seq.info.looping = (seqs[i].flags & kStudioLooping) != 0;
        seq.motionType = seqs[i].motionType;
        seq.motionBone = seqs[i].motionBone;
        seq.numBlends = (std::max)(1, seqs[i].numBlends);
        seq.animIndex = seqs[i].animIndex;
        seq.sequenceGroup = seqs[i].seqGroup;
        sequencesInternal_.push_back(seq);
        sequenceInfos_.push_back(seq.info);
    }

    const StudioTexture* studioTextures = ptrAt<StudioTexture>(data_, static_cast<std::size_t>(header->textureIndex), static_cast<std::size_t>(header->numTextures));
    if (header->numTextures > 0 && !studioTextures) return false;
    textures_.resize(static_cast<std::size_t>(header->numTextures));
    for (int i = 0; i < header->numTextures; ++i) {
        const auto& src = studioTextures[i];
        auto& out = textures_[static_cast<std::size_t>(i)];
        out.name = zeroString(src.name, sizeof(src.name));
        out.width = src.width;
        out.height = src.height;
        out.masked = (src.flags & kTextureMasked) != 0;
        if (src.width <= 0 || src.height <= 0 || src.width > 4096 || src.height > 4096 || src.index < 0) continue;
        const std::size_t count = static_cast<std::size_t>(src.width) * static_cast<std::size_t>(src.height);
        const std::size_t pixels = static_cast<std::size_t>(src.index);
        const std::size_t palette = pixels + count;
        if (pixels > data_.size() || count > data_.size() - pixels || palette > data_.size() || 768u > data_.size() - palette) continue;
        out.rgba.resize(count * 4u);
        for (std::size_t px = 0; px < count; ++px) {
            const std::uint8_t index = data_[pixels + px];
            const std::size_t pal = palette + static_cast<std::size_t>(index) * 3u;
            out.rgba[px*4u + 0u] = data_[pal + 0u];
            out.rgba[px*4u + 1u] = data_[pal + 1u];
            out.rgba[px*4u + 2u] = data_[pal + 2u];
            out.rgba[px*4u + 3u] = (out.masked && index == 255u) ? 0u : 255u;
        }
    }

    std::vector<std::int16_t> skinRefs;
    if (header->numSkinRef > 0 && header->skinIndex >= 0) {
        const auto* refs = ptrAt<std::int16_t>(data_, static_cast<std::size_t>(header->skinIndex), static_cast<std::size_t>(header->numSkinRef));
        if (refs) skinRefs.assign(refs, refs + header->numSkinRef);
    }

    const StudioBodyPart* bodyParts = ptrAt<StudioBodyPart>(data_, static_cast<std::size_t>(header->bodyPartIndex), static_cast<std::size_t>(header->numBodyParts));
    if (header->numBodyParts > 0 && !bodyParts) return false;

    for (int bp = 0; bp < header->numBodyParts; ++bp) {
        if (bodyParts[bp].numModels <= 0 || bodyParts[bp].modelIndex < 0) continue;
        const StudioModel* model = ptrAt<StudioModel>(data_, static_cast<std::size_t>(bodyParts[bp].modelIndex));
        if (!model || model->numVerts <= 0 || model->numVerts > 65536 || model->numMeshes < 0 || model->numMeshes > 4096) continue;

        const auto* positions = ptrAt<float>(data_, static_cast<std::size_t>(model->vertIndex), static_cast<std::size_t>(model->numVerts) * 3u);
        const auto* boneInfo = ptrAt<std::uint8_t>(data_, static_cast<std::size_t>(model->vertInfoIndex), static_cast<std::size_t>(model->numVerts));
        const StudioMesh* studioMeshes = ptrAt<StudioMesh>(data_, static_cast<std::size_t>(model->meshIndex), static_cast<std::size_t>(model->numMeshes));
        if (!positions || !boneInfo || (model->numMeshes > 0 && !studioMeshes)) continue;

        for (int mi = 0; mi < model->numMeshes; ++mi) {
            const auto& sm = studioMeshes[mi];
            if (sm.triIndex < 0) continue;
            int textureIndex = sm.skinRef;
            if (sm.skinRef >= 0 && static_cast<std::size_t>(sm.skinRef) < skinRefs.size()) textureIndex = skinRefs[static_cast<std::size_t>(sm.skinRef)];
            if (textureIndex < 0 || static_cast<std::size_t>(textureIndex) >= textures_.size()) textureIndex = -1;
            const int texW = textureIndex >= 0 && textures_[textureIndex].width > 0 ? textures_[textureIndex].width : 64;
            const int texH = textureIndex >= 0 && textures_[textureIndex].height > 0 ? textures_[textureIndex].height : 64;

            MdlMesh outMesh;
            outMesh.textureIndex = textureIndex;
            std::size_t cursor = static_cast<std::size_t>(sm.triIndex);
            int commandGuard = 0;
            while (commandGuard++ < 100000) {
                const auto* countPtr = ptrAt<std::int16_t>(data_, cursor);
                if (!countPtr) break;
                const int command = *countPtr;
                cursor += sizeof(std::int16_t);
                if (command == 0) break;
                const int count = std::abs(command);
                if (count < 3 || count > 65535) break;

                struct CmdVert { std::int16_t vertex, normal, s, t; };
                const auto* cmdVerts = ptrAt<CmdVert>(data_, cursor, static_cast<std::size_t>(count));
                if (!cmdVerts) break;
                cursor += static_cast<std::size_t>(count) * sizeof(CmdVert);

                std::vector<MdlDrawVertex> temp;
                temp.reserve(static_cast<std::size_t>(count));
                for (int j = 0; j < count; ++j) {
                    const int vi = cmdVerts[j].vertex;
                    if (vi < 0 || vi >= model->numVerts) {
                        temp.push_back({});
                        continue;
                    }
                    MdlDrawVertex v;
                    v.position = glm::vec3(positions[vi*3 + 0], positions[vi*3 + 1], positions[vi*3 + 2]);
                    v.bone = boneInfo[vi];
                    v.uv = glm::vec2(static_cast<float>(cmdVerts[j].s) / static_cast<float>(texW), static_cast<float>(cmdVerts[j].t) / static_cast<float>(texH));
                    temp.push_back(v);
                }

                if (command > 0) { 
                    for (int j = 0; j + 2 < count; ++j) {
                        if ((j & 1) == 0) {
                            outMesh.triangles.push_back(temp[j]);
                            outMesh.triangles.push_back(temp[j + 1]);
                            outMesh.triangles.push_back(temp[j + 2]);
                        } else {
                            outMesh.triangles.push_back(temp[j + 1]);
                            outMesh.triangles.push_back(temp[j]);
                            outMesh.triangles.push_back(temp[j + 2]);
                        }
                    }
                } else { 
                    for (int j = 1; j + 1 < count; ++j) {
                        outMesh.triangles.push_back(temp[0]);
                        outMesh.triangles.push_back(temp[j]);
                        outMesh.triangles.push_back(temp[j + 1]);
                    }
                }
            }
            if (!outMesh.triangles.empty()) meshes_.push_back(std::move(outMesh));
        }
    }

    loaded_ = !meshes_.empty() && !bones_.empty();
    return loaded_;
}

int GoldSrcMdl::sequenceIndex(const std::string& label) const {
    const std::string wanted = lower(label);
    for (std::size_t i = 0; i < sequenceInfos_.size(); ++i) {
        if (lower(sequenceInfos_[i].label) == wanted) return static_cast<int>(i);
    }
    return -1;
}

float GoldSrcMdl::sequenceDuration(int sequence) const {
    if (sequence < 0 || static_cast<std::size_t>(sequence) >= sequenceInfos_.size()) return 0.0f;
    const auto& seq = sequenceInfos_[static_cast<std::size_t>(sequence)];
    if (seq.fps <= 0.0f || seq.frames <= 1) return 0.0f;
    return static_cast<float>(seq.frames - 1) / seq.fps;
}

std::vector<MdlBoneMatrix> GoldSrcMdl::samplePose(int sequenceIndexValue, float timeSeconds) const {
    std::vector<MdlBoneMatrix> result(bones_.size());
    if (bones_.empty()) return result;

    const Sequence* seq = nullptr;
    if (sequenceIndexValue >= 0 && static_cast<std::size_t>(sequenceIndexValue) < sequencesInternal_.size()) {
        seq = &sequencesInternal_[static_cast<std::size_t>(sequenceIndexValue)];
        if (seq->sequenceGroup != 0 || seq->animIndex < 0) seq = nullptr;
    }

    float frameFloat = 0.0f;
    int frame = 0;
    float interp = 0.0f;
    const StudioAnim* animBase = nullptr;
    if (seq) {
        frameFloat = timeSeconds * seq->info.fps;
        const float maxFrame = static_cast<float>((std::max)(1, seq->info.frames - 1));
        if (seq->info.looping && maxFrame > 0.0f) {
            frameFloat = std::fmod(frameFloat, maxFrame);
            if (frameFloat < 0.0f) frameFloat += maxFrame;
        } else {
            frameFloat = std::clamp(frameFloat, 0.0f, (std::max)(0.0f, maxFrame - 0.001f));
        }
        frame = static_cast<int>(frameFloat);
        interp = frameFloat - static_cast<float>(frame);
        animBase = ptrAt<StudioAnim>(data_, static_cast<std::size_t>(seq->animIndex), bones_.size());
        if (!animBase) seq = nullptr;
    }

    std::vector<MdlBoneMatrix> local(bones_.size());
    for (std::size_t i = 0; i < bones_.size(); ++i) {
        const auto& bone = bones_[i];
        float pos[3] = {bone.value[0], bone.value[1], bone.value[2]};
        float angle1[3] = {bone.value[3], bone.value[4], bone.value[5]};
        float angle2[3] = {bone.value[3], bone.value[4], bone.value[5]};

        if (seq && animBase) {
            const StudioAnim* anim = &animBase[i];
            for (int component = 0; component < 3; ++component) {
                float a{}, b{};
                if (decodeAnimComponent(data_, anim, component, frame, interp, a, b)) {
                    pos[component] += (a * (1.0f - interp) + b * interp) * bone.scale[component];
                }
            }
            for (int component = 0; component < 3; ++component) {
                float a{}, b{};
                if (decodeAnimComponent(data_, anim, component + 3, frame, interp, a, b)) {
                    angle1[component] = bone.value[component + 3] + a * bone.scale[component + 3];
                    angle2[component] = bone.value[component + 3] + b * bone.scale[component + 3];
                }
            }

            if (seq->motionBone == static_cast<int>(i)) {
                if (seq->motionType & kStudioX) pos[0] = 0.0f;
                if (seq->motionType & kStudioY) pos[1] = 0.0f;
                if (seq->motionType & kStudioZ) pos[2] = 0.0f;
            }
        }

        const Quat q1 = angleQuaternion(angle1);
        const Quat q2 = angleQuaternion(angle2);
        const Quat q = slerp(q1, q2, interp);
        local[i] = matrixFromQuatPos(q, pos);
    }

    for (std::size_t i = 0; i < bones_.size(); ++i) {
        const int parent = bones_[i].parent;
        if (parent >= 0 && static_cast<std::size_t>(parent) < i) result[i] = concat(result[static_cast<std::size_t>(parent)], local[i]);
        else result[i] = local[i];
    }
    return result;
}

} 
