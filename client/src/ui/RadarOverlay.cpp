/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: RadarOverlay.cpp
    Module: client / src / ui

    Dependencies:
    - Dear ImGui
    - LegacyStrike Client Core
    - LegacyStrike Protocol
    - C++20

    Used assets:
    - User-supplied original Counter-Strike compatible models, maps, textures and sounds may be used for testing and compatibility.
    - Rights to third-party game assets remain with their respective owners.
*/

#include "ui/RadarOverlay.hpp"
#include <imgui.h>
#include <cfloat>
#include <algorithm>
#include <cstdint>
namespace LegacyStrike {
void RadarOverlay::render(unsigned int texture,const Map& map,const ServerSnapshotPacket& snap,std::uint32_t localId) const {
    if(!texture||map.surfaces().empty())return; ImGuiIO& io=ImGui::GetIO(); (void)io;
    ImGui::SetNextWindowPos(ImVec2(20,20)); ImGui::SetNextWindowSize(ImVec2(220,220)); ImGui::SetNextWindowBgAlpha(.12f);
    ImGui::Begin("##radar",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoSavedSettings);
    ImVec2 p=ImGui::GetCursorScreenPos(), sz(200,200); ImGui::Image(reinterpret_cast<ImTextureID>(static_cast<intptr_t>(texture)),sz,ImVec2(0,0),ImVec2(1,1),ImVec4(.20f,1.0f,.25f,.55f));
    float minx=FLT_MAX,maxx=-FLT_MAX,minz=FLT_MAX,maxz=-FLT_MAX; for(const auto&s:map.surfaces())for(const auto&v:s.vertices){minx=(std::min)(minx,v.position.x);maxx=(std::max)(maxx,v.position.x);minz=(std::min)(minz,v.position.z);maxz=(std::max)(maxz,v.position.z);} float dx=(std::max)(.001f,maxx-minx),dz=(std::max)(.001f,maxz-minz);
    const PlayerSnapshot* local=nullptr;for(int i=0;i<snap.playerCount;++i)if(snap.players[i].id==localId)local=&snap.players[i]; ImDrawList* dl=ImGui::GetWindowDrawList();
    for(int i=0;i<snap.playerCount;++i){const auto&pl=snap.players[i];if(!pl.alive)continue;if(local&&pl.team!=local->team&&pl.id!=localId)continue;float u=(pl.position.x-minx)/dx,v=(pl.position.z-minz)/dz;ImVec2 q(p.x+u*sz.x,p.y+(1-v)*sz.y);ImU32 c=pl.id==localId?IM_COL32(255,255,255,255):(pl.team==1?IM_COL32(255,180,60,255):IM_COL32(80,180,255,255));dl->AddCircleFilled(q,pl.id==localId?4.5f:3.5f,c);}
    ImGui::End();
}
}
