/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: GameMenus.cpp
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

#include "ui/GameMenus.hpp"
#include <imgui.h>
#include <algorithm>
#include <string>

namespace LegacyStrike {

std::optional<std::uint8_t> GameMenus::renderTeamSelect(bool visible) const {
    if (!visible) return std::nullopt;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * .5f, io.DisplaySize.y * .5f), ImGuiCond_Always, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(520, 310));
    ImGui::Begin("WYBOR DRUZYNY", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::SetWindowFontScale(1.15f);
    ImGui::TextWrapped("Wybierz druzyne. Menu mozesz ponownie otworzyc klawiszem M.");
    ImGui::Separator();
    std::optional<std::uint8_t> out;
    if (ImGui::Button("TERRORYSCI", ImVec2(-1, 78))) out = 1;
    if (ImGui::Button("ANTYTERRORYSCI", ImVec2(-1, 78))) out = 2;
    ImGui::SetWindowFontScale(1.0f);
    ImGui::End();
    return out;
}

ImTextureID weaponMenuArtwork(const std::string& path, float& aspect);

std::optional<BuySelection> GameMenus::renderBuyMenu(bool visible, double secondsRemaining, bool inBuyZone, int money) const {
    if (!visible) return std::nullopt;
    const auto size = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(size.x*.5f,size.y*.5f),ImGuiCond_Always,ImVec2(.5f,.5f));
    ImGui::SetNextWindowSize(ImVec2(size.x*.86f,size.y*.84f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.07f,.08f,.07f,.96f));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.23f,.25f,.22f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(.40f,.38f,.25f,1));
    ImGui::Begin("BUY MENU",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove);
    ImGui::Text("BUY MENU     $%d     %.0f s",money,secondsRemaining > 0 ? secondsRemaining : 0);
    if (!inBuyZone) ImGui::TextDisabled("Outside buy zone");
    ImGui::Separator();
    std::optional<BuySelection> out;
    struct Item { const char* name; const char* icon; int price; WeaponId weapon; BuyItemType type; bool available; };
    const Item items[][5] = {
        {{"Kevlar","kevlar",0,WeaponId::Knife,BuyItemType::Weapon,false},{"Kevlar + Helmet","armor_helmet",0,WeaponId::Knife,BuyItemType::Weapon,false},{"Flashbang","flashbang",0,WeaponId::Knife,BuyItemType::Weapon,false},{"HE Grenade","hegrenade",0,WeaponId::Knife,BuyItemType::Weapon,false},{"Smoke","smokegrenade",0,WeaponId::Knife,BuyItemType::Weapon,false}},
        {{"Glock","glock",0,WeaponId::Knife,BuyItemType::Weapon,false},{"USP-S","usp_silencer",0,WeaponId::Knife,BuyItemType::Weapon,false},{"Desert Eagle","deagle",kDeaglePrice,WeaponId::Deagle,BuyItemType::Weapon,true}},
        {{"Nova","nova",0,WeaponId::Knife,BuyItemType::Weapon,false},{"MP5","mp5sd",0,WeaponId::Knife,BuyItemType::Weapon,false},{"P90","p90",0,WeaponId::Knife,BuyItemType::Weapon,false}},
        {{"AK-47","ak47",kAk47Price,WeaponId::AK47,BuyItemType::Weapon,true},{"M4A1","m4a1",0,WeaponId::Knife,BuyItemType::Weapon,false},{"AWP","awp",0,WeaponId::Knife,BuyItemType::Weapon,false}},
        {{"AK-47 Ammo","ammobox",kAk47AmmoPrice,WeaponId::AK47,BuyItemType::Ammo,true},{"Deagle Ammo","ammobox",kDeagleAmmoPrice,WeaponId::Deagle,BuyItemType::Ammo,true}}
    };
    const char* categories[] = {"Equipment","Pistols","Mid-Tier","Rifles","Reserve"};
    const float width = (ImGui::GetContentRegionAvail().x-4*ImGui::GetStyle().ItemSpacing.x)/5;
    const float height = (ImGui::GetContentRegionAvail().y-55)/5;
    for(int col=0;col<5;++col) {
        if(col) ImGui::SameLine();
        ImGui::PushID(col);
        ImGui::BeginChild("##category",ImVec2(width,0),true);
        ImGui::TextUnformatted(categories[col]);
        ImGui::Separator();
        for(int row=0;row<5;++row) {
            const auto& item=items[col][row];
            if(!item.name) continue;
            ImGui::PushID(row);
            const float w=ImGui::GetContentRegionAvail().x;
            const auto p=ImGui::GetCursorScreenPos();
            const bool enabled=item.available && inBuyZone && secondsRemaining>0 && money>=item.price;
            ImGui::BeginDisabled(!enabled);
            if(ImGui::Button("##item",ImVec2(w,height))) out=BuySelection{item.type,item.weapon};
            ImGui::EndDisabled();
            auto* draw=ImGui::GetWindowDrawList();
            const auto tint=enabled?IM_COL32(232,194,105,255):IM_COL32(140,140,130,255);
            draw->AddText(ImVec2(p.x+6,p.y+4),tint,item.name);
            float aspect=1;
            const auto icon=weaponMenuArtwork(std::string("ui/weapons/")+item.icon+".svg",aspect);
            if(icon && aspect>0) {
                const float h=(std::min)(height*.48f,w*.82f/aspect);
                const float iw=h*aspect;
                const ImVec2 pos(p.x+(w-iw)*.5f,p.y+(height-h)*.5f);
                draw->AddImage(icon,pos,ImVec2(pos.x+iw,pos.y+h),ImVec2(0,0),ImVec2(1,1),tint);
            }
            const auto price=item.available?"$"+std::to_string(item.price):std::string("Unavailable");
            draw->AddText(ImVec2(p.x+w-ImGui::CalcTextSize(price.c_str()).x-6,p.y+height-ImGui::GetTextLineHeight()-4),tint,price.c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::PopID();
    }
    ImGui::End();
    ImGui::PopStyleColor(3);
    return out;
}

} 
