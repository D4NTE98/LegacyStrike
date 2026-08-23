#include "Renderer.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <functional>
#include <vector>

namespace LegacyStrike {
namespace {

#pragma pack(push, 1)
struct BmpFileHeader {
    std::uint16_t type;
    std::uint32_t size;
    std::uint16_t reserved1;
    std::uint16_t reserved2;
    std::uint32_t pixelOffset;
};
struct BmpInfoHeader {
    std::uint32_t size;
    std::int32_t width;
    std::int32_t height;
    std::uint16_t planes;
    std::uint16_t bitsPerPixel;
    std::uint32_t compression;
    std::uint32_t imageSize;
    std::int32_t xPpm;
    std::int32_t yPpm;
    std::uint32_t colorsUsed;
    std::uint32_t colorsImportant;
};
#pragma pack(pop)

} // namespace

Renderer::~Renderer() {
    // The OpenGL context normally still exists when GameClient::shutdown calls
    // shutdown(). Keep the destructor harmless if it runs later.
}

bool Renderer::loadGameModels() {
    const bool arctic = arcticModel_.load(assetPath("models/player/arctic.mdl"));
    const bool gsg9 = gsg9Model_.load(assetPath("models/player/gsg9.mdl"));
    const bool deagle = deagleViewModel_.load(assetPath("models/weapons/v_deagle.mdl"));
    const bool knife = knifeViewModel_.load(assetPath("models/weapons/v_knife.mdl"));

    clearMdlTextures(arcticTextures_);
    clearMdlTextures(gsg9Textures_);
    clearMdlTextures(deagleTextures_);
    clearMdlTextures(knifeTextures_);

    if (arctic) uploadMdlTextures(arcticModel_, arcticTextures_);
    if (gsg9) uploadMdlTextures(gsg9Model_, gsg9Textures_);
    if (deagle) uploadMdlTextures(deagleViewModel_, deagleTextures_);
    if (knife) uploadMdlTextures(knifeViewModel_, knifeTextures_);
    return arctic && gsg9 && deagle && knife;
}

void Renderer::uploadMdlTextures(const GoldSrcMdl& model, std::vector<unsigned int>& ids) {
    ids.assign(model.textures().size(), 0u);
    for (std::size_t i = 0; i < model.textures().size(); ++i) {
        const auto& texture = model.textures()[i];
        if (texture.width <= 0 || texture.height <= 0 || texture.rgba.empty()) continue;
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.width, texture.height, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, texture.rgba.data());
        ids[i] = id;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::clearMdlTextures(std::vector<unsigned int>& ids) {
    for (const auto id : ids) {
        if (id != 0u) {
            const GLuint glId = static_cast<GLuint>(id);
            glDeleteTextures(1, &glId);
        }
    }
    ids.clear();
}

void Renderer::drawMdl(const GoldSrcMdl& model, const std::vector<unsigned int>& textureIds,
                       int sequence, float timeSeconds, float scale) const {
    if (!model.loaded()) return;
    const auto pose = model.samplePose(sequence, timeSeconds);
    if (pose.empty()) return;

    glDisable(GL_CULL_FACE);
    glColor3f(1.0f, 1.0f, 1.0f);
    for (const auto& mesh : model.meshes()) {
        bool textured = mesh.textureIndex >= 0
            && static_cast<std::size_t>(mesh.textureIndex) < textureIds.size()
            && textureIds[static_cast<std::size_t>(mesh.textureIndex)] != 0u;
        bool masked = false;
        if (mesh.textureIndex >= 0 && static_cast<std::size_t>(mesh.textureIndex) < model.textures().size()) {
            masked = model.textures()[static_cast<std::size_t>(mesh.textureIndex)].masked;
        }

        if (textured) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, textureIds[static_cast<std::size_t>(mesh.textureIndex)]);
        } else {
            glDisable(GL_TEXTURE_2D);
            glColor3f(0.72f, 0.72f, 0.72f);
        }
        if (masked) {
            glEnable(GL_ALPHA_TEST);
            glAlphaFunc(GL_GREATER, 0.5f);
        } else {
            glDisable(GL_ALPHA_TEST);
        }

        glBegin(GL_TRIANGLES);
        for (const auto& vertex : mesh.triangles) {
            glm::vec3 source = vertex.position;
            if (static_cast<std::size_t>(vertex.bone) < pose.size()) {
                source = pose[static_cast<std::size_t>(vertex.bone)].transformPoint(vertex.position);
            }
            // GoldSrc: +X forward, +Y left, +Z up. LegacyStrike/OpenGL:
            // -Z forward, +X right, +Y up. BSP and MDL use the same 1/32 scale.
            const glm::vec3 engine(-source.y * scale, source.z * scale, -source.x * scale);
            if (textured) glTexCoord2f(vertex.uv.x, vertex.uv.y);
            glVertex3f(engine.x, engine.y, engine.z);
        }
        glEnd();
    }
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glColor3f(1.0f, 1.0f, 1.0f);
}

void Renderer::begin3D(int width, int height, float fov, const glm::vec3& cameraPosition, float yaw, float pitch) {
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClearColor(0.055f, 0.060f, 0.065f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const float nearPlane = 0.05f;
    const float farPlane = 320.0f;
    const float top = std::tan(fov * 0.5f * 0.01745329251994329577f) * nearPlane;
    const float right = top * aspect;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-right, right, -top, top, nearPlane, farPlane);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(-pitch, 1.0f, 0.0f, 0.0f);
    glRotatef(yaw, 0.0f, 1.0f, 0.0f);
    glTranslatef(-cameraPosition.x, -cameraPosition.y, -cameraPosition.z);
}

void Renderer::ensureMapTextures(const Map& map) {
    if (cachedMap_ == &map && mapTextureIds_.size() == map.textures().size()) return;
    clearMapTextures();
    cachedMap_ = &map;
    mapTextureIds_.assign(map.textures().size(), 0u);

    for (std::size_t i = 0; i < map.textures().size(); ++i) {
        const auto& texture = map.textures()[i];
        if (!texture.embedded || texture.width <= 0 || texture.height <= 0 || texture.rgba.empty()) continue;

        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.width, texture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, texture.rgba.data());
        mapTextureIds_[i] = id;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::drawWorld(const Map& map) {
    if (!map.surfaces().empty()) {
        ensureMapTextures(map);
        glColor3f(1.0f, 1.0f, 1.0f);

        for (const auto& surface : map.surfaces()) {
            if (surface.vertices.size() < 3) continue;
            const bool hasTexture = surface.textureIndex >= 0
                && static_cast<std::size_t>(surface.textureIndex) < mapTextureIds_.size()
                && mapTextureIds_[static_cast<std::size_t>(surface.textureIndex)] != 0u;

            if (surface.sky) {
                glDisable(GL_TEXTURE_2D);
                glColor3f(0.28f, 0.35f, 0.43f);
            } else if (hasTexture) {
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, mapTextureIds_[static_cast<std::size_t>(surface.textureIndex)]);
                glColor3f(1.0f, 1.0f, 1.0f);
            } else {
                glDisable(GL_TEXTURE_2D);
                const auto color = fallbackColor(surface.textureName);
                glColor3f(color.r, color.g, color.b);
            }

            glBegin(GL_POLYGON);
            for (const auto& v : surface.vertices) {
                if (hasTexture && !surface.sky) glTexCoord2f(v.uv.x, v.uv.y);
                glVertex3f(v.position.x, v.position.y, v.position.z);
            }
            glEnd();
        }
        glDisable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        return;
    }

    glDisable(GL_TEXTURE_2D);
    glColor3f(0.15f, 0.17f, 0.18f);
    glBegin(GL_QUADS);
    glVertex3f(-50.0f, -0.01f, -50.0f);
    glVertex3f(50.0f, -0.01f, -50.0f);
    glVertex3f(50.0f, -0.01f, 50.0f);
    glVertex3f(-50.0f, -0.01f, 50.0f);
    glEnd();

    for (const auto& box : map.boxes()) drawCube(box.center, box.size, box.color);
}

void Renderer::drawPlayers(const ServerSnapshotPacket& snapshot, std::uint32_t localPlayerId) const {
    const float now = static_cast<float>(glfwGetTime());
    for (std::uint8_t i = 0; i < snapshot.playerCount; ++i) {
        const auto& player = snapshot.players[i];
        if (!player.alive || player.id == localPlayerId) continue;

        const glm::vec3 pos(player.position.x, player.position.y, player.position.z);
        const float horizontalSpeed = std::sqrt(player.velocity.x * player.velocity.x + player.velocity.z * player.velocity.z);
        const GoldSrcMdl& model = player.team == 1 ? arcticModel_ : gsg9Model_;
        const auto& textures = player.team == 1 ? arcticTextures_ : gsg9Textures_;

        if (model.loaded()) {
            int sequence = model.sequenceIndex(horizontalSpeed > 0.18f ? "run" : "idle1");
            if (sequence < 0) sequence = 0;
            glPushMatrix();
            // Network position is feet position. GoldSrc player model origin is near
            // the hull centre, around 36 source units above the floor.
            glTranslatef(pos.x, pos.y + (36.0f / 32.0f), pos.z);
            glRotatef(-player.yaw, 0.0f, 1.0f, 0.0f);
            drawMdl(model, textures, sequence, now, 1.0f / 32.0f);
            glPopMatrix();
        } else {
            const glm::vec3 teamColor = player.team == 1 ? glm::vec3(0.62f, 0.54f, 0.36f) : glm::vec3(0.34f, 0.47f, 0.57f);
            drawCube(pos + glm::vec3(0.0f, 0.85f, 0.0f), glm::vec3(0.60f, 1.30f, 0.60f), teamColor);
            drawCube(pos + glm::vec3(0.0f, 1.58f, 0.0f), glm::vec3(0.42f), teamColor * 0.92f);
        }
    }
}

void Renderer::drawViewWeapon(WeaponId weapon, bool firing, bool altFiring, bool reloading) const {
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    const GoldSrcMdl& model = weapon == WeaponId::Knife ? knifeViewModel_ : deagleViewModel_;
    const auto& textures = weapon == WeaponId::Knife ? knifeTextures_ : deagleTextures_;
    if (model.loaded()) {
        int sequence = 0;
        if (weapon == WeaponId::Knife) {
            sequence = model.sequenceIndex(altFiring ? "stab" : (firing ? "midslash1" : "idle"));
        } else {
            sequence = model.sequenceIndex(reloading ? "reload" : (firing ? "shoot1" : "idle1"));
        }
        if (sequence < 0) sequence = 0;

        float animTime = static_cast<float>(glfwGetTime());
        const float duration = model.sequenceDuration(sequence);
        if (duration > 0.001f) animTime = std::fmod(animTime, duration);
        drawMdl(model, textures, sequence, animTime, 1.0f / 32.0f);
    } else {
        glDisable(GL_TEXTURE_2D);
        if (weapon == WeaponId::Knife) {
            drawCube(glm::vec3(0.34f, -0.40f, -0.78f), glm::vec3(0.12f, 0.18f, 0.40f), glm::vec3(0.24f, 0.19f, 0.14f));
            const float slash = (firing || altFiring) ? 0.14f : 0.0f;
            glPushMatrix();
            glRotatef((firing ? -22.0f : 0.0f) + (altFiring ? 18.0f : 0.0f), 0.0f, 0.0f, 1.0f);
            drawCube(glm::vec3(0.20f + slash, -0.18f, -1.04f), glm::vec3(0.055f, 0.055f, 0.78f), glm::vec3(0.70f, 0.72f, 0.70f));
            glPopMatrix();
        } else {
            const float kick = firing ? 0.08f : 0.0f;
            drawCube(glm::vec3(0.36f, -0.36f, -0.92f + kick), glm::vec3(0.20f, 0.19f, 0.72f), glm::vec3(0.15f, 0.16f, 0.17f));
            drawCube(glm::vec3(0.36f, -0.28f, -1.28f + kick), glm::vec3(0.08f, 0.08f, 0.36f), glm::vec3(0.10f, 0.11f, 0.12f));
            drawCube(glm::vec3(0.28f, -0.47f, -0.82f + kick), glm::vec3(0.11f, 0.30f, 0.14f), glm::vec3(0.24f, 0.20f, 0.15f));
        }
    }

    glPopMatrix();
}

void Renderer::drawCrosshair(int width, int height) const {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, width, height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    const float cx = width * 0.5f;
    const float cy = height * 0.5f;
    glColor3f(0.20f, 0.95f, 0.20f);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    glVertex2f(cx - 10.0f, cy); glVertex2f(cx - 3.0f, cy);
    glVertex2f(cx + 3.0f, cy); glVertex2f(cx + 10.0f, cy);
    glVertex2f(cx, cy - 10.0f); glVertex2f(cx, cy - 3.0f);
    glVertex2f(cx, cy + 3.0f); glVertex2f(cx, cy + 10.0f);
    glEnd();

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

unsigned int Renderer::loadBmpTexture(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return 0u;

    BmpFileHeader fh{};
    BmpInfoHeader ih{};
    in.read(reinterpret_cast<char*>(&fh), sizeof(fh));
    in.read(reinterpret_cast<char*>(&ih), sizeof(ih));
    if (!in || fh.type != 0x4D42 || ih.planes != 1 || ih.compression != 0 || ih.width <= 0 || ih.height == 0) return 0u;
    if (ih.bitsPerPixel != 8 && ih.bitsPerPixel != 24 && ih.bitsPerPixel != 32) return 0u;

    const int width = ih.width;
    const int height = std::abs(ih.height);
    const bool bottomUp = ih.height > 0;
    std::vector<std::array<std::uint8_t, 4>> palette;
    if (ih.bitsPerPixel == 8) {
        const std::uint32_t colors = ih.colorsUsed ? ih.colorsUsed : 256u;
        palette.resize(colors);
        for (std::uint32_t i = 0; i < colors; ++i) {
            std::uint8_t bgra[4]{};
            in.read(reinterpret_cast<char*>(bgra), 4);
            if (!in) return 0u;
            palette[i] = {bgra[2], bgra[1], bgra[0], 255u};
        }
    }

    in.seekg(static_cast<std::streamoff>(fh.pixelOffset), std::ios::beg);
    const int bytesPerPixel = ih.bitsPerPixel / 8;
    const std::size_t rowBytesRaw = static_cast<std::size_t>(width) * static_cast<std::size_t>(bytesPerPixel);
    const std::size_t rowStride = (rowBytesRaw + 3u) & ~3u;
    std::vector<std::uint8_t> row(rowStride);
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);

    for (int rowIndex = 0; rowIndex < height; ++rowIndex) {
        in.read(reinterpret_cast<char*>(row.data()), static_cast<std::streamsize>(row.size()));
        if (!in) return 0u;
        const int y = bottomUp ? (height - 1 - rowIndex) : rowIndex;
        for (int x = 0; x < width; ++x) {
            auto* dst = &rgba[(static_cast<std::size_t>(y) * width + x) * 4u];
            if (ih.bitsPerPixel == 8) {
                const std::uint8_t index = row[static_cast<std::size_t>(x)];
                const auto color = index < palette.size() ? palette[index] : std::array<std::uint8_t,4>{0,0,0,255};
                std::memcpy(dst, color.data(), 4u);
            } else {
                const std::size_t src = static_cast<std::size_t>(x) * bytesPerPixel;
                dst[0] = row[src + 2u];
                dst[1] = row[src + 1u];
                dst[2] = row[src + 0u];
                dst[3] = ih.bitsPerPixel == 32 ? row[src + 3u] : 255u;
            }
        }
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

void Renderer::releaseTexture(unsigned int texture) {
    if (texture == 0u) return;
    const GLuint id = static_cast<GLuint>(texture);
    glDeleteTextures(1, &id);
}

void Renderer::clearMapTextures() {
    for (const auto id : mapTextureIds_) {
        if (id != 0u) {
            const GLuint glId = static_cast<GLuint>(id);
            glDeleteTextures(1, &glId);
        }
    }
    mapTextureIds_.clear();
    cachedMap_ = nullptr;
}

void Renderer::shutdown() {
    clearMapTextures();
    clearMdlTextures(arcticTextures_);
    clearMdlTextures(gsg9Textures_);
    clearMdlTextures(deagleTextures_);
    clearMdlTextures(knifeTextures_);
}

glm::vec3 Renderer::fallbackColor(const std::string& name) {
    const auto lowerName = [&]() {
        std::string s = name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }();
    if (lowerName.find("sand") != std::string::npos) return glm::vec3(0.60f, 0.50f, 0.34f);
    if (lowerName.find("crate") != std::string::npos || lowerName.find("crte") != std::string::npos) return glm::vec3(0.38f, 0.31f, 0.21f);
    if (lowerName.find("road") != std::string::npos) return glm::vec3(0.33f, 0.30f, 0.25f);
    if (lowerName.find("black") != std::string::npos) return glm::vec3(0.05f);
    if (lowerName.find("white") != std::string::npos) return glm::vec3(0.78f);
    const std::size_t hash = std::hash<std::string>{}(lowerName);
    const float r = 0.28f + static_cast<float>((hash >> 0u) & 0xffu) / 255.0f * 0.16f;
    const float g = 0.28f + static_cast<float>((hash >> 8u) & 0xffu) / 255.0f * 0.16f;
    const float b = 0.28f + static_cast<float>((hash >> 16u) & 0xffu) / 255.0f * 0.12f;
    return glm::vec3(r, g, b);
}

void Renderer::drawCube(const glm::vec3& center, const glm::vec3& size, const glm::vec3& color) {
    const glm::vec3 h = size * 0.5f;
    const float x0 = center.x - h.x, x1 = center.x + h.x;
    const float y0 = center.y - h.y, y1 = center.y + h.y;
    const float z0 = center.z - h.z, z1 = center.z + h.z;

    glColor3f(color.r, color.g, color.b);
    glBegin(GL_QUADS);
    glVertex3f(x0,y1,z0); glVertex3f(x0,y1,z1); glVertex3f(x1,y1,z1); glVertex3f(x1,y1,z0);
    glVertex3f(x0,y0,z0); glVertex3f(x1,y0,z0); glVertex3f(x1,y0,z1); glVertex3f(x0,y0,z1);
    glVertex3f(x0,y0,z1); glVertex3f(x1,y0,z1); glVertex3f(x1,y1,z1); glVertex3f(x0,y1,z1);
    glVertex3f(x0,y0,z0); glVertex3f(x0,y1,z0); glVertex3f(x1,y1,z0); glVertex3f(x1,y0,z0);
    glVertex3f(x1,y0,z0); glVertex3f(x1,y1,z0); glVertex3f(x1,y1,z1); glVertex3f(x1,y0,z1);
    glVertex3f(x0,y0,z0); glVertex3f(x0,y0,z1); glVertex3f(x0,y1,z1); glVertex3f(x0,y1,z0);
    glEnd();
}

} // namespace LegacyStrike
