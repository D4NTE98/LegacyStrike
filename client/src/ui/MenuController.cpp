/*
    Project: LegacyStrike
    Author: D4NTE
    Repository: github.com/D4NTE98/LegacyStrike.git
    License: GNU General Public License v3.0

    Class/File: MenuController.cpp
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

#include "ui/MenuController.hpp"

#include "LegacyStrike/Map.hpp"
#include "network/NetworkClient.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <unordered_map>
#include <GLFW/glfw3.h>
#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#endif
#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvgrast.h>

namespace LegacyStrike {
namespace {

struct RankArtwork {
    GLuint texture{};
    float aspect{1.0f};
};

RankArtwork rankArtwork(const std::string& relative) {
    static std::unordered_map<std::string, RankArtwork> cache;
    if (const auto it = cache.find(relative); it != cache.end()) return it->second;
    const auto path = assetPath(relative);
    auto* image = nsvgParseFromFile(path.c_str(), "px", 96.0f);
    if (!image) return cache.emplace(relative, RankArtwork{}).first->second;
    RankArtwork result{};
    if (image->width > 0 && image->height > 0) {
        const float scale = 192.0f / (std::max)(image->width, image->height);
        const int width = (std::max)(1, static_cast<int>(image->width * scale + 0.5f));
        const int height = (std::max)(1, static_cast<int>(image->height * scale + 0.5f));
        std::vector<unsigned char> pixels(width * height * 4);
        if (auto* raster = nsvgCreateRasterizer()) {
            nsvgRasterize(raster, image, 0, 0, scale, pixels.data(), width, height, width * 4);
            nsvgDeleteRasterizer(raster);
            GLint previous = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
            glGenTextures(1, &result.texture);
            glBindTexture(GL_TEXTURE_2D, result.texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
            result.aspect = static_cast<float>(width) / height;
        }
    }
    nsvgDelete(image);
    return cache.emplace(relative, result).first->second;
}

GLuint menuBackground() {
    static GLuint texture = []() -> GLuint {
#ifdef _WIN32
        const auto path = std::filesystem::path(assetPath("ui/bg/menu.png"));
        if (!std::filesystem::exists(path)) return 0;
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        IWICImagingFactory* factory = nullptr;
        IWICBitmapDecoder* decoder = nullptr;
        IWICBitmapFrameDecode* frame = nullptr;
        IWICFormatConverter* converter = nullptr;
        GLuint result = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) &&
            SUCCEEDED(decoder->GetFrame(0, &frame)) &&
            SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
            SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
            UINT w = 0, h = 0;
            if (SUCCEEDED(converter->GetSize(&w, &h)) && w && h && w <= 8192 && h <= 8192) {
                std::vector<unsigned char> pixels(static_cast<size_t>(w)*h*4);
                if (SUCCEEDED(converter->CopyPixels(nullptr,w*4,static_cast<UINT>(pixels.size()),pixels.data()))) {
                    glGenTextures(1,&result);
                    glBindTexture(GL_TEXTURE_2D,result);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                    glBindTexture(GL_TEXTURE_2D,0);
                }
            }
        }
        if (converter) converter->Release();
        if (frame) frame->Release();
        if (decoder) decoder->Release();
        if (factory) factory->Release();
        if (SUCCEEDED(initialized)) CoUninitialize();
        return result;
#else
        return 0;
#endif
    }();
    return texture;
}

void drawRank(const std::string& path, float maxWidth, float maxHeight) {
    const auto art = rankArtwork(path);
    if (!art.texture) return;
    const float width = (std::min)(maxWidth, maxHeight * art.aspect);
    ImGui::Image((ImTextureID)(intptr_t)art.texture, ImVec2(width, width / art.aspect));
}

}


bool MenuController::classicMenuItem(const char* label, float width) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    constexpr float height = 38.0f;
    ImGui::InvisibleButton(label, ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    const bool pressed = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    const ImU32 color = ImGui::GetColorU32(
        hovered ? ImVec4(0.96f, 0.78f, 0.34f, 1.0f) : ImVec4(0.80f, 0.80f, 0.72f, 1.0f));
    ImGui::GetWindowDrawList()->AddText(ImVec2(pos.x + 2.0f, pos.y + 8.0f), color, label);
    return pressed;
}

bool MenuController::classicDialogButton(const char* label, const ImVec2& size) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.25f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.34f, 0.35f, 0.27f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.18f, 0.19f, 0.15f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.52f, 0.53f, 0.42f, 1.0f));
    const bool result = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    return result;
}

MainMenuAction MenuController::renderMainMenu(const char* nickname, int activePage) {
    MainMenuAction action = MainMenuAction::None;
    if(activePage >= 0) mainTab_ = activePage;
    const auto size = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(.17f,.19f,.13f,1));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(.17f,.19f,.13f,.94f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.27f,.30f,.21f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.39f,.42f,.29f,1));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(.48f,.50f,.35f,.65f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.91f,.89f,.78f,1));
    ImGui::Begin("##legacy_main", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilledMultiColor(ImVec2(0,0), size, IM_COL32(91,99,66,255),
        IM_COL32(62,70,47,255), IM_COL32(19,23,15,255), IM_COL32(35,42,26,255));
    if (const auto bg = menuBackground()) {
        draw->AddImage((ImTextureID)(intptr_t)bg, ImVec2(0,0), size);
        draw->AddRectFilled(ImVec2(0,0),size,IM_COL32(0,0,0,55));
    }
    const char* tabs[] = {"HOME","PLAY","INVENTORY","PROFILE","OPTIONS","EXIT"};
    const float navWidth = (size.x * .72f - 5.0f * ImGui::GetStyle().ItemSpacing.x) / 6.0f;
    ImGui::SetCursorPosX(size.x * .14f);
    for (int i=0;i<6;++i) {
        if(i) ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, i==mainTab_ ? ImVec4(.39f,.43f,.27f,1) : ImVec4(.20f,.23f,.16f,1));
        if(ImGui::Button(tabs[i],ImVec2(navWidth,36))) {
            if(i==1) { mainTab_=1; if(activePage>=0) action=MainMenuAction::Home; }
            else if(i==4) { mainTab_=4; action=MainMenuAction::Settings; }
            else if(i==5) action=MainMenuAction::Quit;
            else { mainTab_=i; if(activePage>=0) action=MainMenuAction::Home; }
        }
        ImGui::PopStyleColor();
    }
    const float margin = (std::max)(16.0f,size.x*.14f);
    const float width = size.x-2*margin;
    ImGui::SetCursorPos(ImVec2(margin,48));
    ImGui::SetWindowFontScale(1.3f);
    ImGui::TextUnformatted("LEGACYSTRIKE");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SetCursorPos(ImVec2(margin,82));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16,16));
    const float height=(std::max)(160.0f,size.y-110);
    const float sidebar=width*.29f;
    ImGui::BeginGroup();
    ImGui::BeginChild("##profile_side",ImVec2(sidebar,235),true,ImGuiWindowFlags_AlwaysUseWindowPadding);
    ImGui::TextColored(ImVec4(.91f,.72f,.32f,1),"PLAYER PROFILE");
    ImGui::Separator();
    ImGui::SetWindowFontScale(1.2f);
    ImGui::TextUnformatted(nickname && *nickname ? nickname : "Player");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Spacing();
    drawRank("ui/ranks/1.svg", 48, 48);
    ImGui::TextUnformatted("Recruit | Level 1");
    ImGui::ProgressBar(0.0f, ImVec2(-1, 10), "");
    ImGui::TextDisabled("0 / 5000 XP");
    ImGui::Separator();
    ImGui::TextDisabled("COMPETITIVE");
    drawRank("ui/mm_ranks/0.svg", 120, 44);
    ImGui::TextColored(ImVec4(.87f,.73f,.39f,1),"Unranked");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::EndChild();
    ImGui::BeginChild("##social",ImVec2(sidebar,(std::max)(100.0f,height-243)),true,ImGuiWindowFlags_AlwaysUseWindowPadding);
    ImGui::TextColored(ImVec4(.91f,.72f,.32f,1),"FRIENDS / COMMUNITY");
    ImGui::Separator();
    ImGui::TextDisabled("Friends service not connected");
    ImGui::Spacing();
    ImGui::TextDisabled("No friends loaded");
    ImGui::EndChild();
    ImGui::EndGroup();
    ImGui::SameLine();
    if(activePage>=0) {
        ImGui::PopStyleVar(); ImGui::End(); ImGui::PopStyleColor(6); ImGui::PopStyleVar(); return action;
    }
    ImGui::BeginChild("##dashboard_body",ImVec2(width-sidebar-ImGui::GetStyle().ItemSpacing.x,height),true,ImGuiWindowFlags_AlwaysUseWindowPadding);
    if(mainTab_==1) {
        ImGui::TextColored(ImVec4(.91f,.72f,.32f,1),"WYBOR ROZGRYWKI / CHOOSE GAME MODE");
        ImGui::Separator();
        ImGui::TextWrapped("Wybierz tryb gry, aby dolaczyc do walki.");
        const char* names[] = {"LISTA SERWEROW", "TURNIEJOWY 5vs5", "SKRZYDLOWY 2vs2", "TRENING NA BOTY"};
        const char* descriptions[] = {"Przegladaj dostepne serwery i dolacz do rozgrywki.", "Rywalizacja dwoch piecioosobowych druzyn.", "Szybkie mecze dwuosobowych druzyn.", "Trening z komputerowymi przeciwnikami."};
        const char* buttons[] = {"SZUKAJ SERWEROW", "ZNAJDZ MECZ", "DOLACZ", "ROZPOCZNIJ TRENING"};
        const float rowHeight = (std::max)(108.0f,(ImGui::GetContentRegionAvail().y-32.0f)/4.0f);
        for(int i=0;i<4;++i) {
            ImGui::PushID(i);
            ImGui::BeginChild("##mode",ImVec2(0,rowHeight),true,ImGuiWindowFlags_AlwaysUseWindowPadding);
            ImGui::TextColored(ImVec4(.91f,.72f,.32f,1),"%s",names[i]);
            ImGui::TextWrapped("%s",descriptions[i]);
            if(i!=0) ImGui::TextDisabled("Tryb w przygotowaniu");
            ImGui::BeginDisabled(i!=0);
            if(ImGui::Button(buttons[i],ImVec2(-1,28))) action=MainMenuAction::Servers;
            ImGui::EndDisabled();
            ImGui::EndChild();
            ImGui::PopID();
        }
    } else if(mainTab_==2) {
        ImGui::TextUnformatted("INVENTORY");
        ImGui::Separator();
        const char* weapons[]={"AK-47","Desert Eagle","Knife"};
        for(int i=0;i<3;++i) {
            if(i) ImGui::SameLine();
            ImGui::PushID(i);
            if(ImGui::Selectable(weapons[i],inventorySelection_==i,0,ImVec2(ImGui::GetContentRegionAvail().x/(3-i),65))) inventorySelection_=i;
            ImGui::PopID();
        }
        ImGui::Spacing();
        ImGui::Text("%s | Default",weapons[inventorySelection_]);
        ImGui::TextDisabled("Original model");
        ImGui::TextWrapped("Custom skin support is planned. Default weapons are currently available.");
    } else if(mainTab_==3) {
        ImGui::TextUnformatted("PROFILE / RANK");
        ImGui::Separator();
        ImGui::Text("Nickname: %s",nickname && *nickname ? nickname : "Player");
        ImGui::TextUnformatted("Competitive rank: Unranked");
        ImGui::TextDisabled("Online statistics and rank progression are not connected.");
    } else {
        ImGui::TextColored(ImVec4(.91f,.72f,.32f,1),"WELCOME TO LEGACYSTRIKE");
        ImGui::Separator();
        ImGui::SetWindowFontScale(1.35f);
        ImGui::TextUnformatted("CLASSIC TACTICAL MULTIPLAYER");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::TextWrapped("Explore Dust II, join a server and play with the classic weapon loadout.");
        if(ImGui::Button("PLAY",ImVec2(-1,56))) mainTab_=1;
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextUnformatted("DEVELOPMENT UPDATE");
        ImGui::TextWrapped("Graphics and materials: HDR lighting, cascaded shadows and improved texture loading.");
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::End();
    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar();
    return action;
}

ServerMenuAction MenuController::renderServers(
    char* nickname,
    std::size_t nicknameCapacity,
    char* serverAddress,
    std::size_t serverAddressCapacity,
    const std::vector<ServerBrowserEntry>& servers) {
    ServerMenuAction action = ServerMenuAction::None;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x*.3488f + ImGui::GetStyle().ItemSpacing.x,82));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x*.5112f - ImGui::GetStyle().ItemSpacing.x,(std::max)(160.0f,io.DisplaySize.y-110)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.23f, 0.27f, 0.19f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.47f, 0.48f, 0.37f, 1.0f));
    ImGui::Begin("##servers", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    ImGui::SetWindowFontScale(1.15f);
    ImGui::TextColored(ImVec4(0.88f, 0.86f, 0.72f, 1.0f), "LISTA SERWEROW");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();

    if (ImGui::BeginTable("##server_table", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp, ImVec2(0, (std::max)(90.0f,io.DisplaySize.y-345)))) {
        ImGui::TableSetupColumn("NAZWA SERWERA", ImGuiTableColumnFlags_WidthStretch, 2.6f);
        ImGui::TableSetupColumn("GRACZE", ImGuiTableColumnFlags_WidthFixed, 95.0f);
        ImGui::TableSetupColumn("PING", ImGuiTableColumnFlags_WidthFixed, 75.0f);
        ImGui::TableSetupColumn("TRYB GRY", ImGuiTableColumnFlags_WidthStretch, 1.2f);
        ImGui::TableSetupColumn("LOKALIZACJA", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();

        for (int i = 0; i < static_cast<int>(servers.size()); ++i) {
            const auto& server = servers[static_cast<std::size_t>(i)];
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const std::string label = (server.online ? "" : "[OFFLINE] ") + server.name + "##srv" + std::to_string(i);
            if (ImGui::Selectable(label.c_str(), selectedServer_ == i, ImGuiSelectableFlags_SpanAllColumns)) { selectedServer_ = i; std::snprintf(serverAddress, serverAddressCapacity, "%s", server.address.c_str()); }
            ImGui::TableSetColumnIndex(1); ImGui::Text("%u / %u", server.players, server.maxPlayers);
            ImGui::TableSetColumnIndex(2); ImGui::Text("%ums", server.online ? server.ping : 0u);
            ImGui::TableSetColumnIndex(3); ImGui::TextUnformatted(server.gameMode.c_str());
            ImGui::TableSetColumnIndex(4); ImGui::TextUnformatted(server.location.c_str());
        }
        ImGui::EndTable();
    }

    if (!servers.empty()) selectedServer_ = (std::clamp)(selectedServer_, 0, static_cast<int>(servers.size()) - 1);

    ImGui::Separator();
    ImGui::TextUnformatted("Nick"); ImGui::SameLine(); ImGui::SetNextItemWidth(240); ImGui::InputText("##server_nick", nickname, nicknameCapacity);
    ImGui::TextUnformatted("Adres"); ImGui::SameLine(); ImGui::SetNextItemWidth(260); ImGui::InputText("##server_address", serverAddress, serverAddressCapacity);
    ImGui::Dummy(ImVec2(0, 10));

    if (classicDialogButton("POLACZ", ImVec2(130, 34))) action = ServerMenuAction::Connect;
    ImGui::SameLine();
    if (classicDialogButton("ODSWIEZ", ImVec2(130, 34))) action = ServerMenuAction::Refresh;
    ImGui::SameLine();
    if (classicDialogButton("WSTECZ", ImVec2(130, 34))) action = ServerMenuAction::Back;

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    return action;
}

SettingsMenuAction MenuController::renderSettings(MenuSettingsBinding b) {
    SettingsMenuAction action = SettingsMenuAction::None;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x*.3488f + ImGui::GetStyle().ItemSpacing.x,82));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x*.5112f - ImGui::GetStyle().ItemSpacing.x,(std::max)(160.0f,io.DisplaySize.y-110)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.23f, 0.27f, 0.19f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.47f, 0.48f, 0.37f, 1.0f));
    ImGui::Begin("##options", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    ImGui::TextColored(ImVec4(0.88f, 0.86f, 0.72f, 1.0f), "OPCJE");
    ImGui::Separator();

    const char* tabs[] = {"MULTIPLAYER", "KLAWIATURA", "MYSZ", "DZWIEK", "WIDEO"};
    for (int i = 0; i < 5; ++i) {
        if (i) ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, i == settingsTab_ ? ImVec4(0.34f, 0.35f, 0.27f, 1.0f) : ImVec4(0.20f, 0.21f, 0.17f, 1.0f));
        if (ImGui::Button(tabs[i], ImVec2((ImGui::GetWindowWidth()-48.0f)/5.0f,26))) settingsTab_ = i;
        ImGui::PopStyleColor();
    }

    ImGui::Dummy(ImVec2(0, 8));
    ImGui::BeginChild("##option_body", ImVec2(0, (std::max)(90.0f,io.DisplaySize.y-310)), true);
    if (settingsTab_ == 0) {
        ImGui::TextUnformatted("Nazwa gracza");
        ImGui::SetNextItemWidth(310);
        ImGui::InputText("##settings_nick", b.nickname, b.nicknameCapacity);
        ImGui::Dummy(ImVec2(0, 12));
        ImGui::TextDisabled("Ustawienia sieciowe i avatar pojawia sie w kolejnych wersjach.");
    } else if (settingsTab_ == 1) {
        if (ImGui::BeginTable("##binds", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupColumn("AKCJA");
            ImGui::TableSetupColumn("KLAWISZ");
            const char* binds[][2] = {
                {"Do przodu", "W"}, {"Do tylu", "S"}, {"W lewo", "A"}, {"W prawo", "D"},
                {"Skok", "SPACE"}, {"Przeladowanie", "R"}, {"Pistolet", "2"}, {"Noz", "3"},
                {"Bron podstawowa AK-47", "1"}, {"Pistolet Deagle", "2"}, {"Noz", "3"}, {"Czat druzynowy", "T"}, {"Czat globalny", "Y"}, {"Reka broni", "H"},
                {"Kamera 1P/3P (dev)", "K"}, {"Tabela wynikow", "TAB"}
            };
            for (const auto& row : binds) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(row[0]);
                ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(row[1]);
            }
            ImGui::EndTable();
        }
    } else if (settingsTab_ == 2) {
        ImGui::TextUnformatted("Czulosc myszy");
        ImGui::SetNextItemWidth(360);
        ImGui::SliderFloat("##sensitivity", b.sensitivity, 0.02f, 0.30f, "%.2f");
        ImGui::Checkbox("Odwroc os pionowa myszy", b.reverseMouseY);
        ImGui::Checkbox("Surowe wejscie myszy (raw input)", b.rawMouse);
        ImGui::Dummy(ImVec2(0, 10));
        ImGui::TextDisabled("Domyslnie ruch myszy odpowiada kierunkowi kamery.");
    } else if (settingsTab_ == 3) {
        ImGui::TextUnformatted("Glosnosc glowna");
        ImGui::SetNextItemWidth(360);
        float volumePercent = *b.masterVolume * 100.0f;
        if (ImGui::SliderFloat("##volume", &volumePercent, 0.0f, 100.0f, "%.0f%%", ImGuiSliderFlags_None)) {
            *b.masterVolume = volumePercent / 100.0f;
        }
        ImGui::TextDisabled("wieloglosowy WAV - dzwieki nie przerywaja sie wzajemnie.");
    } else if (settingsTab_ == 4) {
        ImGui::TextUnformatted("Wideo");
        ImGui::Checkbox("Synchronizacja pionowa (VSync)", b.vsync);
        ImGui::Separator();
        if(b.ssao) ImGui::Checkbox("SSAO", b.ssao);
        if(b.bloom) ImGui::Checkbox("Bloom", b.bloom);
        if(b.fxaa) ImGui::Checkbox("FXAA", b.fxaa);
        if(b.shadows) ImGui::Checkbox("Dynamic sun shadows", b.shadows);
        if(b.damageFeedback) ImGui::Checkbox("Damage feedback", b.damageFeedback);
        if(b.landingShake) ImGui::Checkbox("Landing camera shake", b.landingShake);
        ImGui::Text("FOV: 85 (stale)");
        ImGui::Text("Rozdzielczosc okna: dynamiczna");
        ImGui::Separator();
        ImGui::TextUnformatted("Celownik");
        ImGui::SetNextItemWidth(360);
        ImGui::SliderFloat("Wielkosc##crosshair", b.crosshairSize, 0.5f, 3.0f, "%.2fx");
        ImGui::ColorEdit3("Kolor##crosshair", b.crosshairColor, ImGuiColorEditFlags_NoInputs);
    }
    ImGui::EndChild();

    if (classicDialogButton("OK", ImVec2(95, 27))) action = SettingsMenuAction::Accept;
    ImGui::SameLine();
    if (classicDialogButton("ANULUJ", ImVec2(95, 27))) action = SettingsMenuAction::Cancel;
    ImGui::SameLine();
    if (classicDialogButton("ZASTOSUJ", ImVec2(105, 27))) action = SettingsMenuAction::Apply;

    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar();
    return action;
}

PauseMenuAction MenuController::renderPauseMenu() {
    PauseMenuAction action = PauseMenuAction::None;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::SetNextWindowBgAlpha(0.30f);
    ImGui::Begin("##pause_overlay", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    const float blockY = (std::max)(40.0f, io.DisplaySize.y - 235.0f);
    ImGui::SetCursorPos(ImVec2(48.0f, blockY));
    ImGui::TextColored(ImVec4(0.84f, 0.78f, 0.56f, 1.0f), "LEGACYSTRIKE");
    ImGui::Dummy(ImVec2(0, 5));
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("WROC DO GRY")) action = PauseMenuAction::Resume;
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("USTAWIENIA")) action = PauseMenuAction::Settings;
    ImGui::SetCursorPosX(48.0f);
    if (classicMenuItem("ROZLACZ")) action = PauseMenuAction::Disconnect;
    ImGui::End();
    return action;
}

ImTextureID weaponMenuArtwork(const std::string& path, float& aspect) {
    const auto art = rankArtwork(path);
    aspect = art.aspect;
    return (ImTextureID)(intptr_t)art.texture;
}

void MenuController::applyStyle() {
    auto& io = ImGui::GetIO();
    ImFont* font = nullptr;
#ifdef _WIN32
    font = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/tahoma.ttf", 17.0f);
#endif
    for (const char* name : {"ui/fonts/Poppins-Regular.ttf", "fonts/Poppins-Regular.ttf", "ui/fonts/Exo2-Regular.ttf"}) {
        const auto path = assetPath(name);
        if (std::filesystem::exists(path)) {
            if (auto* custom = io.Fonts->AddFontFromFileTTF(path.c_str(), 17.0f)) { font = custom; break; }
        }
    }
    if (font) io.FontDefault = font;
    io.FontGlobalScale = font ? 1.0f : 1.35f;
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 0.0f;
    style.GrabRounding = 0.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.FramePadding = ImVec2(6.0f, 4.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);

    auto& c = style.Colors;
    c[ImGuiCol_Text] = ImVec4(0.82f, 0.82f, 0.74f, 1.0f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.46f, 0.47f, 0.41f, 1.0f);
    c[ImGuiCol_WindowBg] = ImVec4(0.105f, 0.11f, 0.085f, 0.98f);
    c[ImGuiCol_ChildBg] = ImVec4(0.075f, 0.080f, 0.064f, 0.70f);
    c[ImGuiCol_Border] = ImVec4(0.47f, 0.48f, 0.37f, 1.0f);
    c[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.16f, 0.13f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.20f, 0.21f, 0.17f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.23f, 0.24f, 0.19f, 1.0f);
    c[ImGuiCol_Button] = ImVec4(0.24f, 0.25f, 0.20f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.34f, 0.35f, 0.27f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.18f, 0.19f, 0.15f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.27f, 0.28f, 0.22f, 1.0f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.36f, 0.37f, 0.28f, 1.0f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.68f, 0.62f, 0.35f, 1.0f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.85f, 0.72f, 0.33f, 1.0f);
    c[ImGuiCol_CheckMark] = ImVec4(0.90f, 0.74f, 0.30f, 1.0f);
}

} 
