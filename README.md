# LegacyStrike

![LegacyStrike logo](https://i.imgur.com/AyAVpSH.png)

![C++](https://img.shields.io/badge/C%2B%2B-20-00599C)
![OpenGL](https://img.shields.io/badge/Renderer-OpenGL-5586A4)
![Platform](https://img.shields.io/badge/Platform-Windows-64734A)
![License](https://img.shields.io/badge/License-GPLv3-8B7950)
![Status](https://img.shields.io/badge/Status-In%20development-D5AE56)

LegacyStrike is an independent tactical first-person shooter built in C++20, inspired by classic Counter-Strike, Half-Life and modern competitive shooters. The project combines GoldSrc asset compatibility with a custom renderer, movement simulation and dedicated multiplayer server.

**Current version:** 0.4.0 · **Development milestone:** 0.5.0

## Features

- First-person movement, jumping, bunny hopping and configurable controls.
- Dedicated ENet multiplayer server and AI bots.
- GoldSrc BSP maps, WAD textures and MDL weapon models.
- Experimental PBR lighting, HDR framebuffer, ACES tone mapping, bloom, depth-based ambient occlusion and cascaded shadows with PCF.
- Static GPU vertex buffers and external GLSL shaders.
- Classic olive-and-gold dashboard inspired by CS 1.6, with server browser, settings, profile and inventory tabs.
- SVG rank artwork support and optional Poppins / Exo 2 fonts.
- Server-only MySQL connection and initial account, profile and inventory database schema.

The project is under active development. Rendering features are experimental; authentication, persistent player progression, skin selection and ranked matchmaking are not yet complete.

## Technology

| Component | Technology |
| --- | --- |
| Language | C++20 |
| Rendering | OpenGL compatibility profile, GLSL |
| Window and input | GLFW |
| Mathematics | GLM |
| Networking | ENet |
| Interface | Dear ImGui, NanoSVG |
| Database | MySQL / MariaDB Connector/C (server only) |
| Build | CMake, Visual Studio 2022 |

## Getting started (Windows x64)

Install Git, CMake and Visual Studio 2022 with the Desktop development with C++ workload, MSVC and Windows SDK.

```bat
git clone -b development/tactical-foundation https://github.com/D4NTE98/LegacyStrike.git
cd LegacyStrike
build.bat
```

CMake downloads the main dependencies and attempts to provision MariaDB Connector/C if it is not installed. Internet access is required for the initial build. If connector provisioning fails, install Connector/C x64 and configure `MARIADB_INCLUDE_DIR` and `MARIADB_LIBRARY`.

| Executable | Location |
| --- | --- |
| Game client | `build/Release/legacystrike_client.exe` |
| Dedicated server | `build/Release/legacystrike_server.exe` |

For subsequent updates, run `update.bat`. It fetches the development branch, performs a fast-forward pull and builds Release without forcibly resetting local changes.

## Dedicated server

Create a MySQL database and import [server/database/schema.sql](server/database/schema.sql). Create a restricted database user and place a private `server_mysql.ini` next to the server executable.

```ini
[mysql]
host=127.0.0.1
port=3306
database=legacystrike
user=legacystrike_server
password=CHANGE_ME
```

Never commit real credentials. Both `server_mysql.ini` and `server.mysql.ini` are ignored by Git. The client does not link the database connector or receive database credentials.

```bat
build\Release\legacystrike_server.exe --port 27015 --maxplayers 10
```

The server logs its database connection status and currently requires a successful connection to start. Account authentication and profile synchronization are planned, not implemented. Do not expose the database directly to game clients.

## Assets

```text
assets/
  maps/          BSP maps
  wads/          External GoldSrc textures
  models/        MDL models
  shaders/       World and postprocessing GLSL
  ui/
    ranks/       Experience levels 1–40
    mm_ranks/    Competitive ranks 0–18
    wingm_ranks/ Wingman artwork
    dangerzone/  Danger Zone ranks 1–15
    maps-icons/  Map artwork
    fonts/       Optional Poppins-Regular.ttf or Exo2-Regular.ttf
```

Supply compatible assets from your own legally obtained files where needed. Missing WAD textures may use fallback colors. Rank artwork and custom fonts are optional.

## Project structure

```text
client/src/       Game client, UI, rendering, input and networking
server/src/       Dedicated server and database connection
server/database/  SQL schema and example configuration
shared/           Movement, maps, ballistics and protocol
engine/           Model loading and shared engine functionality
assets/           Game resources
scripts/          Windows build scripts
```

## Roadmap

- **0.5 — Graphics & Materials:** BSP lightmaps, material textures, renderer stabilization, graphics presets.
- **0.6 — Weapons & Movement:** recoil, weapon customization, animations and movement refinement.
- **0.7 — Competitive:** 5v5 bomb mode, team economy, bots, networking improvements.
- **0.8 — Interface:** integrated dashboard, HUD, inventory and weapon previews.
- **0.9 — Online & Progression:** secure account authentication, persistent XP, ranks, statistics, matchmaking and inventory.

Security work includes encrypted authentication, password hashing, session validation and server-authoritative match results. These are planned requirements, not current guarantees.

## Development

Active development: [development/tactical-foundation](https://github.com/D4NTE98/LegacyStrike/tree/development/tactical-foundation) · [Pull request #2](https://github.com/D4NTE98/LegacyStrike/pull/2).

## License

Project source code is licensed under GNU GPL v3. Third-party assets and libraries retain their respective licenses. LegacyStrike is an independent project and is not affiliated with Valve or Riot Games.

Developed by **D4NTE**.
