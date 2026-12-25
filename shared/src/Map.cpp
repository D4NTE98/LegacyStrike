/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: Map.cpp
    Module: shared / src

    Dependencies:
    - GLM
    - LegacyStrike Shared Core
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "LegacyStrike/Map.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <glm/geometric.hpp>

namespace LegacyStrike {
namespace {

constexpr int kBspVersion = 30;
constexpr int kHeaderLumps = 15;
constexpr int kLumpEntities = 0;
constexpr int kLumpPlanes = 1;
constexpr int kLumpTextures = 2;
constexpr int kLumpVertices = 3;
constexpr int kLumpTexInfo = 6;
constexpr int kLumpFaces = 7;
constexpr int kLumpLighting = 8;
constexpr int kLumpClipNodes = 9;
constexpr int kLumpEdges = 12;
constexpr int kLumpSurfEdges = 13;
constexpr int kLumpModels = 14;
constexpr int kContentsSolid = -2;
constexpr float kPlayerHullHalfHeightSource = 36.0f;

#pragma pack(push, 1)
struct Lump { std::int32_t offset; std::int32_t length; };
struct BspHeader { std::int32_t version; Lump lumps[kHeaderLumps]; };
struct DVertex { float p[3]; };
struct DPlane { float normal[3]; float dist; std::int32_t type; };
struct DTexInfo { float vecs[2][4]; std::int32_t miptex; std::int32_t flags; };
struct DEdge { std::uint16_t v[2]; };
struct DFace {
    std::int16_t plane;
    std::int16_t side;
    std::int32_t firstEdge;
    std::int16_t numEdges;
    std::int16_t texInfo;
    std::uint8_t styles[4];
    std::int32_t lightOffset;
};
struct DClipNode { std::int32_t plane; std::int16_t children[2]; };
struct DModel {
    float mins[3];
    float maxs[3];
    float origin[3];
    std::int32_t headNode[4];
    std::int32_t visLeafs;
    std::int32_t firstFace;
    std::int32_t numFaces;
};
struct MipTex {
    char name[16];
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t offsets[4];
};
struct WadHeader { char magic[4]; std::int32_t count; std::int32_t directoryOffset; };
struct WadEntry {
    std::int32_t filePos;
    std::int32_t diskSize;
    std::int32_t size;
    std::uint8_t type;
    std::uint8_t compression;
    std::uint8_t pad1;
    std::uint8_t pad2;
    char name[16];
};
#pragma pack(pop)

static_assert(sizeof(BspHeader) == 124);
static_assert(sizeof(DVertex) == 12);
static_assert(sizeof(DPlane) == 20);
static_assert(sizeof(DTexInfo) == 40);
static_assert(sizeof(DEdge) == 4);
static_assert(sizeof(DFace) == 20);
static_assert(sizeof(DClipNode) == 8);
static_assert(sizeof(DModel) == 64);
static_assert(sizeof(MipTex) == 40);

std::string trimZero(const char* text, std::size_t n) {
    std::size_t len = 0;
    while (len < n && text[len] != '\0') ++len;
    return std::string(text, len);
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

template <typename T>
std::vector<T> readLumpArray(const std::vector<std::uint8_t>& file, const BspHeader& header, int lumpIndex) {
    std::vector<T> out;
    if (lumpIndex < 0 || lumpIndex >= kHeaderLumps) return out;
    const auto& lump = header.lumps[lumpIndex];
    if (lump.offset < 0 || lump.length < 0) return out;
    const auto begin = static_cast<std::size_t>(lump.offset);
    const auto length = static_cast<std::size_t>(lump.length);
    if (begin > file.size() || length > file.size() - begin || length % sizeof(T) != 0) return out;
    out.resize(length / sizeof(T));
    if (!out.empty()) std::memcpy(out.data(), file.data() + begin, length);
    return out;
}

std::unordered_map<std::string, std::string> parseEntityBlock(const std::string& block) {
    std::unordered_map<std::string, std::string> result;
    std::size_t p = 0;
    while (p < block.size()) {
        p = block.find('"', p);
        if (p == std::string::npos) break;
        const auto keyEnd = block.find('"', p + 1);
        if (keyEnd == std::string::npos) break;
        const auto valueStart = block.find('"', keyEnd + 1);
        if (valueStart == std::string::npos) break;
        const auto valueEnd = block.find('"', valueStart + 1);
        if (valueEnd == std::string::npos) break;
        result[block.substr(p + 1, keyEnd - p - 1)] = block.substr(valueStart + 1, valueEnd - valueStart - 1);
        p = valueEnd + 1;
    }
    return result;
}

bool parseVec3(const std::string& text, glm::vec3& out) {
    std::istringstream ss(text);
    ss >> out.x >> out.y >> out.z;
    return static_cast<bool>(ss);
}


bool decodeMipTexture(const std::vector<std::uint8_t>& bytes, std::size_t mtBase, MapTexture& out) {
    if (mtBase + sizeof(MipTex) > bytes.size()) return false;
    MipTex mt{}; std::memcpy(&mt, bytes.data() + mtBase, sizeof(mt));
    if (mt.width == 0 || mt.height == 0 || mt.width > 4096 || mt.height > 4096 || mt.offsets[0] == 0) return false;
    const std::size_t pixelCount = static_cast<std::size_t>(mt.width) * static_cast<std::size_t>(mt.height);
        const std::size_t pixels = mtBase + static_cast<std::size_t>(mt.offsets[0]);
    const std::size_t paletteCountPos = mtBase + static_cast<std::size_t>(mt.offsets[3]) + pixelCount / 64u;
    if (pixels + pixelCount > bytes.size() || paletteCountPos + 2u > bytes.size()) return false;
    std::uint16_t paletteCount{}; std::memcpy(&paletteCount, bytes.data() + paletteCountPos, 2u);
    if (paletteCount == 0 || paletteCount > 256) return false;
    const std::size_t palettePos = paletteCountPos + 2u;
    if (palettePos + static_cast<std::size_t>(paletteCount) * 3u > bytes.size()) return false;
    out.name = trimZero(mt.name, sizeof(mt.name)); out.width = static_cast<int>(mt.width); out.height = static_cast<int>(mt.height);
    out.rgba.resize(pixelCount * 4u);
    for (std::size_t px = 0; px < pixelCount; ++px) {
        const std::uint8_t pi = bytes[pixels + px]; const std::size_t pal = std::min<std::size_t>(pi, paletteCount - 1u) * 3u;
        out.rgba[px*4u+0u]=bytes[palettePos+pal+0u]; out.rgba[px*4u+1u]=bytes[palettePos+pal+1u]; out.rgba[px*4u+2u]=bytes[palettePos+pal+2u]; out.rgba[px*4u+3u]=255u;
    }
    return true;
}

bool loadTextureFromWad(const std::string& wadPath, const std::string& textureName, MapTexture& out) {
    std::ifstream in(wadPath, std::ios::binary); if(!in) return false;
    in.seekg(0,std::ios::end); const auto len=in.tellg(); if(len < static_cast<std::streamoff>(sizeof(WadHeader))) return false; in.seekg(0);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(len)); in.read(reinterpret_cast<char*>(bytes.data()),len); if(!in)return false;
    WadHeader h{}; std::memcpy(&h,bytes.data(),sizeof(h)); if(std::memcmp(h.magic,"WAD3",4)!=0 || h.count<=0 || h.count>8192 || h.directoryOffset<0) return false;
    const std::size_t dir=static_cast<std::size_t>(h.directoryOffset); if(dir + static_cast<std::size_t>(h.count)*sizeof(WadEntry) > bytes.size()) return false;
    const std::string wanted=lower(textureName);
    for(int i=0;i<h.count;++i){ WadEntry e{}; std::memcpy(&e,bytes.data()+dir+static_cast<std::size_t>(i)*sizeof(WadEntry),sizeof(e)); if(e.compression!=0||e.filePos<0)continue; if(lower(trimZero(e.name,16))!=wanted)continue; MapTexture temp=out; if(decodeMipTexture(bytes,static_cast<std::size_t>(e.filePos),temp)){temp.embedded=false;temp.procedural=false;out=std::move(temp);return true;} }
    return false;
}

std::vector<std::string> wadCandidates(const std::string& wadList, const std::string& bspPath) {
    namespace fs = std::filesystem;
    std::vector<std::string> out;
    const auto add = [&](const fs::path& path) {
        const auto value = path.lexically_normal().string();
        if (std::find(out.begin(), out.end(), value) == out.end()) out.push_back(value);
    };
    const auto mapDir = fs::path(bspPath).parent_path();
    const std::vector<fs::path> roots = {
        fs::path(assetPath("wads")), fs::path(assetPath("")),
        mapDir, mapDir.parent_path(), mapDir.parent_path() / "wads",
        fs::path("cstrike"), fs::path("valve")
    };
    std::string item;
    std::istringstream ss(wadList);
    while (std::getline(ss, item, ';')) {
        std::replace(item.begin(), item.end(), '\\', '/');
        const auto base = fs::path(item).filename();
        if (base.empty()) continue;
        for (const auto& root : roots) add(root / base);
    }
    for (const auto& root : roots) {
        std::error_code ec;
        for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            if (lower(it->path().extension().string()) == ".wad") add(it->path());
        }
    }
    return out;
}

std::array<std::uint8_t, 3> proceduralBaseColor(const std::string& textureName) {
    const std::string n = lower(textureName);
    if (n.find("wood") != std::string::npos || n.find("crate") != std::string::npos) return {118, 88, 54};
    if (n.find("metal") != std::string::npos || n.find("door") != std::string::npos) return {92, 94, 88};
    if (n.find("brick") != std::string::npos) return {134, 92, 66};
    if (n.find("sand") != std::string::npos || n.find("dust") != std::string::npos) return {164, 137, 92};
    if (n.find("floor") != std::string::npos || n.find("crete") != std::string::npos || n.find("concrete") != std::string::npos) return {124, 119, 101};
    if (n.find("tile") != std::string::npos) return {132, 128, 108};

    std::uint32_t hash = 2166136261u;
    for (const unsigned char c : textureName) {
        hash ^= c;
        hash *= 16777619u;
    }
    return {
        static_cast<std::uint8_t>(92u + ((hash >> 0u) & 47u)),
        static_cast<std::uint8_t>(88u + ((hash >> 8u) & 43u)),
        static_cast<std::uint8_t>(72u + ((hash >> 16u) & 39u))
    };
}

void generateProceduralTexture(MapTexture& texture) {
    if (!texture.rgba.empty()) return;

    const int width = std::clamp(texture.width > 0 ? texture.width : 64, 16, 256);
    const int height = std::clamp(texture.height > 0 ? texture.height : 64, 16, 256);
    const auto base = proceduralBaseColor(texture.name);
    texture.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);

    std::uint32_t seed = 2166136261u;
    for (const unsigned char c : texture.name) { seed = (seed ^ c) * 16777619u; }

    const bool brick = lower(texture.name).find("brick") != std::string::npos;
    const bool wood = lower(texture.name).find("wood") != std::string::npos || lower(texture.name).find("crate") != std::string::npos;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            std::uint32_t noise = seed ^ (static_cast<std::uint32_t>(x) * 73856093u) ^ (static_cast<std::uint32_t>(y) * 19349663u);
            noise ^= noise >> 13u; noise *= 1274126177u; noise ^= noise >> 16u;
            float shade = 0.88f + static_cast<float>(noise & 31u) / 31.0f * 0.18f;

            if (brick) {
                const int row = y / 16;
                const int shiftedX = x + ((row & 1) ? 8 : 0);
                if ((y % 16) <= 1 || (shiftedX % 24) <= 1) shade *= 0.55f;
            } else if (wood) {
                if ((x % 24) <= 1) shade *= 0.65f;
                shade *= 0.92f + 0.08f * std::sin(static_cast<float>(y) * 0.18f + static_cast<float>(x) * 0.03f);
            } else {
                if ((x % 32) == 0 || (y % 32) == 0) shade *= 0.83f;
            }

            const std::size_t o = (static_cast<std::size_t>(y) * width + x) * 4u;
            texture.rgba[o + 0u] = static_cast<std::uint8_t>(std::clamp(base[0] * shade, 0.0f, 255.0f));
            texture.rgba[o + 1u] = static_cast<std::uint8_t>(std::clamp(base[1] * shade, 0.0f, 255.0f));
            texture.rgba[o + 2u] = static_cast<std::uint8_t>(std::clamp(base[2] * shade, 0.0f, 255.0f));
            texture.rgba[o + 3u] = 255u;
        }
    }

    
    
    
    if (texture.width <= 0) texture.width = width;
    if (texture.height <= 0) texture.height = height;
    texture.procedural = true;
}

bool legacyBoxOverlaps(const glm::vec3& feet, const MapBox& box) {
    constexpr float radius = 0.32f;
    constexpr float height = 1.80f;
    const glm::vec3 half = box.size * 0.5f;
    const float playerMinY = feet.y;
    const float playerMaxY = feet.y + height;
    if (playerMaxY <= box.center.y - half.y || playerMinY >= box.center.y + half.y) return false;
    return feet.x > box.center.x - half.x - radius && feet.x < box.center.x + half.x + radius
        && feet.z > box.center.z - half.z - radius && feet.z < box.center.z + half.z + radius;
}

} 

std::string assetPath(const std::string& relative) {
#ifdef LEGACYSTRIKE_ASSET_DIR
    return std::string(LEGACYSTRIKE_ASSET_DIR) + "/" + relative;
#else
    return std::string("assets/") + relative;
#endif
}

bool Map::load(const std::string& path) {
    sourcePath_ = path;
    boxes_.clear();
    spawns_.clear();
    surfaces_.clear();
    textures_.clear();
    bspPlanes_.clear();
    bspClipNodes_.clear();
    bspPlayerHullHeadNode_ = -1;
    bspStaticSolidHulls_.clear();
    bspLoaded_ = false;
    skyName_ = "default";
    wadList_.clear();

    const auto ext = lower(std::filesystem::path(path).extension().string());
    if (ext == ".bsp") return loadBsp30(path);
    return loadLegacyMap(path);
}

bool Map::loadLegacyMap(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream ss(line);
        std::string token;
        ss >> token;

        if (token == "name") {
            std::getline(ss >> std::ws, name_);
        } else if (token == "spawn") {
            SpawnPoint spawn;
            ss >> spawn.team >> spawn.position.x >> spawn.position.y >> spawn.position.z;
            if (ss) spawns_.push_back(spawn);
        } else if (token == "box") {
            MapBox box;
            ss >> box.center.x >> box.center.y >> box.center.z
               >> box.size.x >> box.size.y >> box.size.z
               >> box.color.r >> box.color.g >> box.color.b;
            if (ss) boxes_.push_back(box);
        }
    }

    if (spawns_.empty()) {
        spawns_.push_back({glm::vec3(-4.0f, 0.0f, 0.0f), 1});
        spawns_.push_back({glm::vec3(4.0f, 0.0f, 0.0f), 2});
    }
    return true;
}

bool Map::loadBsp30(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size < static_cast<std::streamoff>(sizeof(BspHeader))) return false;
    in.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> file(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(file.data()), static_cast<std::streamsize>(size));
    if (!in) return false;

    BspHeader header{};
    std::memcpy(&header, file.data(), sizeof(header));
    if (header.version != kBspVersion) return false;

    const auto vertices = readLumpArray<DVertex>(file, header, kLumpVertices);
    const auto planes = readLumpArray<DPlane>(file, header, kLumpPlanes);
    const auto texInfos = readLumpArray<DTexInfo>(file, header, kLumpTexInfo);
    const auto edges = readLumpArray<DEdge>(file, header, kLumpEdges);
    const auto surfEdges = readLumpArray<std::int32_t>(file, header, kLumpSurfEdges);
    const auto faces = readLumpArray<DFace>(file, header, kLumpFaces);
    const auto clipNodes = readLumpArray<DClipNode>(file, header, kLumpClipNodes);
    const auto models = readLumpArray<DModel>(file, header, kLumpModels);
    if (vertices.empty() || texInfos.empty() || edges.empty() || surfEdges.empty() || faces.empty() || models.empty()) return false;

    name_ = std::filesystem::path(path).stem().string();
    bspLoaded_ = true;

    bspPlanes_.reserve(planes.size());
    for (const auto& p : planes) {
        bspPlanes_.push_back({glm::vec3(p.normal[0], p.normal[1], p.normal[2]), p.dist});
    }
    bspClipNodes_.reserve(clipNodes.size());
    for (const auto& n : clipNodes) {
        BspClipNode node;
        node.plane = n.plane;
        node.children[0] = n.children[0];
        node.children[1] = n.children[1];
        bspClipNodes_.push_back(node);
    }
    
    
    
    bspPlayerHullHeadNode_ = models.front().headNode[1];

    
    const auto& entityLump = header.lumps[kLumpEntities];
    if (entityLump.offset >= 0 && entityLump.length > 0
        && static_cast<std::size_t>(entityLump.offset) + static_cast<std::size_t>(entityLump.length) <= file.size()) {
        const std::string entities(reinterpret_cast<const char*>(file.data() + entityLump.offset), static_cast<std::size_t>(entityLump.length));
        std::size_t p = 0;
        while ((p = entities.find('{', p)) != std::string::npos) {
            const auto end = entities.find('}', p + 1);
            if (end == std::string::npos) break;
            const auto kv = parseEntityBlock(entities.substr(p + 1, end - p - 1));
            const auto c = kv.find("classname");
            const auto o = kv.find("origin");
            if (c != kv.end() && c->second == "worldspawn") {
                const auto sky = kv.find("skyname");
                if (sky != kv.end() && !sky->second.empty()) skyName_ = sky->second;
                const auto wad = kv.find("wad");
                if (wad != kv.end()) wadList_ = wad->second;
            }
            if (c != kv.end()) {
                
                
                
                
                const auto modelIt = kv.find("model");
                if (modelIt != kv.end() && !modelIt->second.empty() && modelIt->second[0] == '*') {
                    const bool solidBrush = c->second == "func_breakable"
                        || c->second == "func_wall"
                        || c->second == "func_door"
                        || c->second == "func_door_rotating"
                        || c->second == "func_pushable";
                    if (solidBrush) {
                        try {
                            const int modelIndex = std::stoi(modelIt->second.substr(1));
                            if (modelIndex > 0 && static_cast<std::size_t>(modelIndex) < models.size()) {
                                const int head = models[static_cast<std::size_t>(modelIndex)].headNode[1];
                                if (head >= 0) bspStaticSolidHulls_.push_back({head});
                            }
                        } catch (...) {
                        }
                    }
                }
            }
            if (c != kv.end() && o != kv.end()) {
                int team = 0;
                if (c->second == "info_player_deathmatch") team = 1;
                else if (c->second == "info_player_start") team = 2;
                if (team != 0) {
                    glm::vec3 sourceOrigin;
                    if (parseVec3(o->second, sourceOrigin)) {
                        sourceOrigin.z -= kPlayerHullHalfHeightSource;
                        spawns_.push_back({sourceToEngine(sourceOrigin, bspScale_), team});
                    }
                }
            }
            p = end + 1;
        }
    }

    if (spawns_.empty()) {
        spawns_.push_back({glm::vec3(0.0f), 1});
        spawns_.push_back({glm::vec3(2.0f, 0.0f, 0.0f), 2});
    }

    
    
    const auto& texLump = header.lumps[kLumpTextures];
    if (texLump.offset >= 0 && texLump.length >= 4
        && static_cast<std::size_t>(texLump.offset) + static_cast<std::size_t>(texLump.length) <= file.size()) {
        const std::size_t texBase = static_cast<std::size_t>(texLump.offset);
        std::int32_t count = 0;
        std::memcpy(&count, file.data() + texBase, sizeof(count));
        if (count > 0 && count < 4096 && 4u + static_cast<std::size_t>(count) * 4u <= static_cast<std::size_t>(texLump.length)) {
            textures_.resize(static_cast<std::size_t>(count));
            for (int i = 0; i < count; ++i) {
                std::int32_t relative = -1;
                std::memcpy(&relative, file.data() + texBase + 4u + static_cast<std::size_t>(i) * 4u, 4u);
                if (relative < 0) continue;
                const std::size_t mtBase = texBase + static_cast<std::size_t>(relative);
                if (mtBase + sizeof(MipTex) > file.size()) continue;
                MipTex mt{};
                std::memcpy(&mt, file.data() + mtBase, sizeof(mt));
                auto& out = textures_[static_cast<std::size_t>(i)];
                out.name = trimZero(mt.name, sizeof(mt.name));
                out.width = static_cast<int>(mt.width);
                out.height = static_cast<int>(mt.height);
                if (mt.offsets[0] == 0 || mt.width == 0 || mt.height == 0 || mt.width > 4096 || mt.height > 4096) continue;

                const std::size_t pixelCount = static_cast<std::size_t>(mt.width) * static_cast<std::size_t>(mt.height);
                                const std::size_t pixels = mtBase + static_cast<std::size_t>(mt.offsets[0]);
                const std::size_t paletteCountPos = mtBase + static_cast<std::size_t>(mt.offsets[3]) + pixelCount / 64u;
                if (pixels + pixelCount > file.size() || paletteCountPos + 2u > file.size()) continue;
                std::uint16_t paletteCount = 0;
                std::memcpy(&paletteCount, file.data() + paletteCountPos, 2u);
                if (paletteCount == 0 || paletteCount > 256) continue;
                const std::size_t palettePos = paletteCountPos + 2u;
                if (palettePos + static_cast<std::size_t>(paletteCount) * 3u > file.size()) continue;

                out.rgba.resize(pixelCount * 4u);
                for (std::size_t px = 0; px < pixelCount; ++px) {
                    const std::uint8_t index = file[pixels + px];
                    const std::size_t palIndex = std::min<std::size_t>(index, paletteCount - 1u) * 3u;
                    out.rgba[px * 4u + 0u] = file[palettePos + palIndex + 0u];
                    out.rgba[px * 4u + 1u] = file[palettePos + palIndex + 1u];
                    out.rgba[px * 4u + 2u] = file[palettePos + palIndex + 2u];
                    out.rgba[px * 4u + 3u] = 255u;
                }
                out.embedded = true;
            }
        }
    }

    
    
    
    const auto externalWads = wadCandidates(wadList_, path);
    for (auto& texture : textures_) {
        if (!texture.rgba.empty() || texture.name.empty()) continue;
        for (const auto& wad : externalWads) { if (loadTextureFromWad(wad, texture.name, texture)) break; }
        if (texture.rgba.empty()) {
            const auto base = proceduralBaseColor(texture.name);
            texture.width = (std::clamp)(texture.width, 1, 4096);
            texture.height = (std::clamp)(texture.height, 1, 4096);
            texture.rgba.resize(static_cast<std::size_t>(texture.width) * texture.height * 4u);
            for (std::size_t i = 0; i < texture.rgba.size(); i += 4) {
                texture.rgba[i] = base[0]; texture.rgba[i+1] = base[1];
                texture.rgba[i+2] = base[2]; texture.rgba[i+3] = 255;
            }
            texture.procedural = true;
        }
    }

    const auto& lightLump = header.lumps[kLumpLighting];
    const std::size_t lightBase = lightLump.offset >= 0 ? static_cast<std::size_t>(lightLump.offset) : 0u;
    const std::size_t lightLength = lightLump.length > 0 ? static_cast<std::size_t>(lightLump.length) : 0u;

    surfaces_.reserve(faces.size());
    for (const auto& face : faces) {
        if (face.numEdges < 3 || face.texInfo < 0 || static_cast<std::size_t>(face.texInfo) >= texInfos.size()) continue;
        const auto& ti = texInfos[static_cast<std::size_t>(face.texInfo)];
        if (ti.miptex < 0) continue;

        MapSurface surface;
        surface.textureIndex = ti.miptex;
        if (static_cast<std::size_t>(ti.miptex) < textures_.size()) surface.textureName = textures_[static_cast<std::size_t>(ti.miptex)].name;
        const auto lname = lower(surface.textureName);
        if (lname == "clip" || lname == "aaatrigger" || lname == "origin") continue;
        surface.sky = lname == "sky" || lname.rfind("sky", 0) == 0;

        const int texWidth = (surface.textureIndex >= 0 && static_cast<std::size_t>(surface.textureIndex) < textures_.size() && textures_[surface.textureIndex].width > 0)
            ? textures_[surface.textureIndex].width : 64;
        const int texHeight = (surface.textureIndex >= 0 && static_cast<std::size_t>(surface.textureIndex) < textures_.size() && textures_[surface.textureIndex].height > 0)
            ? textures_[surface.textureIndex].height : 64;

        surface.vertices.reserve(static_cast<std::size_t>(face.numEdges));
        float minS = std::numeric_limits<float>::max();
        float minT = std::numeric_limits<float>::max();
        float maxS = -std::numeric_limits<float>::max();
        float maxT = -std::numeric_limits<float>::max();
        for (int edgeOffset = 0; edgeOffset < face.numEdges; ++edgeOffset) {
            const std::int64_t surfIndex = static_cast<std::int64_t>(face.firstEdge) + edgeOffset;
            if (surfIndex < 0 || static_cast<std::size_t>(surfIndex) >= surfEdges.size()) continue;
            const std::int32_t se = surfEdges[static_cast<std::size_t>(surfIndex)];
            const std::size_t edgeIndex = static_cast<std::size_t>(std::abs(se));
            if (edgeIndex >= edges.size()) continue;
            const std::uint16_t vertexIndex = se >= 0 ? edges[edgeIndex].v[0] : edges[edgeIndex].v[1];
            if (static_cast<std::size_t>(vertexIndex) >= vertices.size()) continue;
            const auto& src = vertices[vertexIndex];
            const glm::vec3 sourcePos(src.p[0], src.p[1], src.p[2]);
            const float s = sourcePos.x * ti.vecs[0][0] + sourcePos.y * ti.vecs[0][1] + sourcePos.z * ti.vecs[0][2] + ti.vecs[0][3];
            const float t = sourcePos.x * ti.vecs[1][0] + sourcePos.y * ti.vecs[1][1] + sourcePos.z * ti.vecs[1][2] + ti.vecs[1][3];
            minS = (std::min)(minS, s); maxS = (std::max)(maxS, s);
            minT = (std::min)(minT, t); maxT = (std::max)(maxT, t);
            surface.vertices.push_back({sourceToEngine(sourcePos, bspScale_), glm::vec2(s / texWidth, t / texHeight)});
        }

        if (surface.vertices.size() >= 3) {
            const glm::vec3 e1 = surface.vertices[1].position - surface.vertices[0].position;
            const glm::vec3 e2 = surface.vertices[2].position - surface.vertices[0].position;
            const glm::vec3 n = glm::cross(e1, e2);
            if (glm::length(n) > 0.00001f) surface.normal = glm::normalize(n);
        }

        
        
        
        if (!surface.sky && face.lightOffset >= 0 && lightLength > 0 && minS <= maxS && minT <= maxT) {
            const int lightMinS = static_cast<int>(std::floor(minS / 16.0f));
            const int lightMinT = static_cast<int>(std::floor(minT / 16.0f));
            const int lightMaxS = static_cast<int>(std::ceil(maxS / 16.0f));
            const int lightMaxT = static_cast<int>(std::ceil(maxT / 16.0f));
            const int lightW = (std::max)(1, lightMaxS - lightMinS + 1);
            const int lightH = (std::max)(1, lightMaxT - lightMinT + 1);
            const std::size_t sampleCount = static_cast<std::size_t>(lightW) * static_cast<std::size_t>(lightH);
            const std::size_t offset = static_cast<std::size_t>(face.lightOffset);
            if (offset <= lightLength && sampleCount <= (lightLength - offset) / 3u && lightBase + offset + sampleCount * 3u <= file.size()) {
                double sum = 0.0;
                const std::uint8_t* light = file.data() + lightBase + offset;
                for (std::size_t i = 0; i < sampleCount; ++i) {
                    const double r = light[i * 3u + 0u];
                    const double g = light[i * 3u + 1u];
                    const double b = light[i * 3u + 2u];
                    sum += (r + g + b) / 3.0;
                }
                const float normalized = static_cast<float>(sum / static_cast<double>(sampleCount) / 255.0);
                surface.light = std::clamp(0.14f + std::pow(normalized, 0.85f) * 1.04f, 0.14f, 1.12f);
            }
        }

        if (surface.vertices.size() >= 3) surfaces_.push_back(std::move(surface));
    }

    return true;
}

glm::vec3 Map::spawnFor(std::size_t playerIndex, int team) const {
    if (spawns_.empty()) return glm::vec3(0.0f);

    if (team > 0) {
        std::vector<const SpawnPoint*> filtered;
        for (const auto& spawn : spawns_) {
            if (spawn.team == team || spawn.team == 0) filtered.push_back(&spawn);
        }
        if (!filtered.empty()) return filtered[playerIndex % filtered.size()]->position;
    }
    return spawns_[playerIndex % spawns_.size()].position;
}

bool Map::isPlayerSolid(const glm::vec3& feetPosition) const {
    if (bspLoaded_ && bspPlayerHullHeadNode_ >= 0 && !bspClipNodes_.empty() && !bspPlanes_.empty()) {
        const glm::vec3 source = engineFeetToSourceOrigin(feetPosition);
        if (hullPointContents(source, bspPlayerHullHeadNode_) == kContentsSolid) return true;
        for (const auto& hull : bspStaticSolidHulls_) {
            if (hull.headNode >= 0 && hullPointContents(source, hull.headNode) == kContentsSolid) return true;
        }
        return false;
    }
    if (feetPosition.y < -0.001f) return true;
    for (const auto& box : boxes_) {
        if (legacyBoxOverlaps(feetPosition, box)) return true;
    }
    return false;
}

bool Map::isGrounded(const glm::vec3& feetPosition, float probe) const {
    if (!bspLoaded_) return feetPosition.y <= 0.001f;
    glm::vec3 below = feetPosition;
    below.y -= (std::max)(probe, 0.01f);
    return isPlayerSolid(below);
}

glm::vec3 Map::tracePlayerMove(const glm::vec3& startFeet, const glm::vec3& endFeet) const {
    if (!bspLoaded_) return isPlayerSolid(endFeet) ? startFeet : endFeet;
    const glm::vec3 delta = endFeet - startFeet;
    const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (distance < 0.00001f) return startFeet;

    const int steps = std::clamp(static_cast<int>(std::ceil(distance / 0.045f)), 1, 96);
    glm::vec3 previous = startFeet;
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const glm::vec3 candidate = startFeet + delta * t;
        if (!isPlayerSolid(candidate)) {
            previous = candidate;
            continue;
        }

        glm::vec3 lo = previous;
        glm::vec3 hi = candidate;
        for (int j = 0; j < 9; ++j) {
            const glm::vec3 mid = (lo + hi) * 0.5f;
            if (isPlayerSolid(mid)) hi = mid;
            else lo = mid;
        }
        return lo;
    }
    return endFeet;
}


float Map::raycastWorld(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) const {
    return raycastWorldDetailed(origin, direction, maxDistance).distance;
}

RaycastHit Map::raycastWorldDetailed(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) const {
    RaycastHit result{};
    result.distance = maxDistance;
    result.position = origin + direction * maxDistance;
    constexpr float eps = 1e-6f;

    if (!surfaces_.empty()) {
        for (const auto& surface : surfaces_) {
            if (surface.sky || surface.vertices.size() < 3) continue;
            const glm::vec3 a = surface.vertices[0].position;
            for (std::size_t i = 1; i + 1 < surface.vertices.size(); ++i) {
                const glm::vec3 b = surface.vertices[i].position;
                const glm::vec3 c = surface.vertices[i + 1].position;
                const glm::vec3 e1 = b - a;
                const glm::vec3 e2 = c - a;
                const glm::vec3 p = glm::cross(direction, e2);
                const float det = glm::dot(e1, p);
                if (std::abs(det) < eps) continue;
                const float invDet = 1.0f / det;
                const glm::vec3 tvec = origin - a;
                const float u = glm::dot(tvec, p) * invDet;
                if (u < 0.0f || u > 1.0f) continue;
                const glm::vec3 q = glm::cross(tvec, e1);
                const float v = glm::dot(direction, q) * invDet;
                if (v < 0.0f || u + v > 1.0f) continue;
                const float t = glm::dot(e2, q) * invDet;
                if (t <= 0.001f || t >= result.distance) continue;

                glm::vec3 normal = surface.normal;
                if (glm::dot(normal, direction) > 0.0f) normal = -normal;
                result.hit = true;
                result.distance = t;
                result.position = origin + direction * t;
                result.normal = normal;
            }
        }
        return result;
    }

    for (const auto& box : boxes_) {
        const glm::vec3 half = box.size * 0.5f;
        const glm::vec3 bmin = box.center - half;
        const glm::vec3 bmax = box.center + half;
        float tmin = 0.0f;
        float tmax = result.distance;
        int hitAxis = -1;
        float hitSign = 1.0f;
        bool hit = true;
        for (int axis = 0; axis < 3; ++axis) {
            const float o = origin[axis];
            const float d = direction[axis];
            if (std::abs(d) < eps) {
                if (o < bmin[axis] || o > bmax[axis]) { hit = false; break; }
            } else {
                float t1 = (bmin[axis] - o) / d;
                float t2 = (bmax[axis] - o) / d;
                float sign = -1.0f;
                if (t1 > t2) { std::swap(t1, t2); sign = 1.0f; }
                if (t1 > tmin) { tmin = t1; hitAxis = axis; hitSign = sign; }
                tmax = (std::min)(tmax, t2);
                if (tmin > tmax) { hit = false; break; }
            }
        }
        if (hit && tmin > 0.001f && tmin < result.distance) {
            result.hit = true;
            result.distance = tmin;
            result.position = origin + direction * tmin;
            result.normal = glm::vec3(0.0f);
            if (hitAxis >= 0) result.normal[hitAxis] = hitSign;
        }
    }
    return result;
}

int Map::hullPointContents(const glm::vec3& sourceOrigin, int headNode) const {
    int node = headNode;
    int guard = 0;
    while (node >= 0 && guard++ < 65536) {
        if (static_cast<std::size_t>(node) >= bspClipNodes_.size()) return kContentsSolid;
        const auto& clip = bspClipNodes_[static_cast<std::size_t>(node)];
        if (clip.plane < 0 || static_cast<std::size_t>(clip.plane) >= bspPlanes_.size()) return kContentsSolid;
        const auto& plane = bspPlanes_[static_cast<std::size_t>(clip.plane)];
        const float d = sourceOrigin.x * plane.normal.x + sourceOrigin.y * plane.normal.y + sourceOrigin.z * plane.normal.z - plane.dist;
        node = clip.children[d < 0.0f ? 1 : 0];
    }
    return node;
}

glm::vec3 Map::engineFeetToSourceOrigin(const glm::vec3& feetPosition) const {
    glm::vec3 source = engineToSource(feetPosition, bspScale_);
    source.z += kPlayerHullHalfHeightSource;
    return source;
}

glm::vec3 Map::sourceToEngine(const glm::vec3& source, float scale) {
    return glm::vec3(-source.y * scale, source.z * scale, -source.x * scale);
}

glm::vec3 Map::engineToSource(const glm::vec3& engine, float scale) {
    if (std::abs(scale) < std::numeric_limits<float>::epsilon()) return glm::vec3(0.0f);
    const float inv = 1.0f / scale;
    return glm::vec3(-engine.z * inv, -engine.x * inv, engine.y * inv);
}

} 
