/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: ModelAsset.hpp
    Module: engine / include / LegacyStrike

    Dependencies:
    - GLM
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#pragma once

#include <string>
#include <utility>

namespace LegacyStrike {


class ModelAsset {
public:
    explicit ModelAsset(std::string source = {}) : source_(std::move(source)) {}

    [[nodiscard]] const std::string& source() const { return source_; }
    [[nodiscard]] bool loaded() const { return loaded_; }

    void setSource(std::string source) { source_ = std::move(source); }
    void setLoaded(bool loaded) { loaded_ = loaded; }

private:
    std::string source_;
    bool loaded_{false};
};

} 
