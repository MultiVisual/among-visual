<div align="center">

<img src="assets/logo.png" alt="Among Visual Logo" width="140" />

# Among Visual

**Client-side visual mod for Among Us — Liquid Glass menu, cosmetics, winter/space atmosphere, player-to-player visual sync, and zero game file edits.**

[![English](https://img.shields.io/badge/lang-English-FF387C?style=flat-square)](README.md)
[![Українська](https://img.shields.io/badge/lang-%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D1%81%D1%8C%D0%BA%D0%B0-1E1F26?style=flat-square)](README.uk.md)
[![Русский](https://img.shields.io/badge/lang-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-1E1F26?style=flat-square)](README.ru.md)

<p>
  <a href="https://github.com/MultiVisual/among-visual/releases/latest"><img src="https://img.shields.io/github/v/release/MultiVisual/among-visual?style=for-the-badge&color=FF387C&label=RELEASE" alt="Latest Release" /></a>
  <a href="https://github.com/MultiVisual/among-visual/releases"><img src="https://img.shields.io/github/downloads/MultiVisual/among-visual/total?style=for-the-badge&color=FFB03A&label=DOWNLOADS" alt="Downloads" /></a>
  <img src="https://img.shields.io/badge/License-All_Rights_Reserved-1E1F26?style=for-the-badge" alt="License" />
  <img src="https://img.shields.io/badge/Platform-Windows_10%2F11_(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17_%7C_D3D11_%7C_IL2CPP-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Tech Stack" />
  <a href="https://discord.gg/PhByFpv6pc"><img src="https://img.shields.io/badge/Discord-Join_Community-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord" /></a>
</p>

**[Download](#download)** • **[Showcase](#showcase)** • **[Features](#features)** • **[Quick Start](#quick-start)** • **[Build](#build)** • **[Architecture](#architecture)** • **[Community](#community)**

</div>

---

<a id="download"></a>
## ⬇️ Download

<div align="center">

<a href="https://github.com/MultiVisual/among-visual/releases/latest">
  <img src="https://img.shields.io/badge/Download_Latest_Release-AmongVisual.zip_(v1.0)-FF387C?style=for-the-badge&logo=github&logoColor=white" alt="Download Latest Release" />
</a>

</div>

<br />

| Artifact | Platform | Requirements |
| :--- | :--- | :--- |
| **`AmongVisual.zip`** (`AmongVisual.exe` + `AmongVisual.dll`) | Windows 10 / 11 (x64) | Among Us (Steam, Unity 2022.3.44f1, Direct3D 11, IL2CPP) |

> [!NOTE]
> **Strictly cosmetic & fair-play.** No impostor reveal, no role ESP, no wallhacks, no ghost leaks, no speed/cooldown cheats, and **zero game files modified**. Closing the launcher or clicking **Вычистить** cleanly restores everything.

> [!IMPORTANT]
> The binaries are not code-signed and attach to the running game process, so Windows SmartScreen or antivirus software may show a warning. You can inspect the source and build it yourself with Visual Studio C++ Build Tools.

---

<a id="showcase"></a>
## 🖼️ Showcase

<div align="center">

<p><img src="docs/menu.png" alt="Look tab" width="820" /><br /><sub>Look tab</sub></p>
<p><img src="docs/cosmetics.png" alt="Cosmetics, drawn over stand-in characters" width="820" /><br /><sub>Cosmetics, drawn over stand-in characters</sub></p>

<table>
<tr>
<td align="center" width="50%"><img src="docs/atmosphere.png" alt="Atmosphere" width="100%" /><br /><sub>Atmosphere</sub></td>
<td align="center" width="50%"><img src="docs/sync.png" alt="Visual sync with friends" width="100%" /><br /><sub>Visual sync with friends</sub></td>
</tr>
<tr>
<td align="center" width="50%"><img src="docs/style.png" alt="Style" width="100%" /><br /><sub>Style</sub></td>
<td align="center" width="50%"><img src="docs/launcher.png" alt="Launcher" width="100%" /><br /><sub>Launcher</sub></td>
</tr>
</table>

</div>

---

<a id="features"></a>
## ✨ Key Features

- **✨ Character Cosmetics** — Halo, Santa hat, crown, cat and fox ears, horns; animated angel / demon / cyber wings, cape and ribbons; footprints, visor shimmer, aura, floor ring and a floating mini-pet (nine to choose from, including a troll cook, a fluffy spider and a shade with a lantern). Lit 3D models with fur, knit, feather and metal materials, hidden by crates, walls and darkness together with their owner. Drawn only on crewmates the game itself is showing you.
- **🤝 Player-to-Player Visual Sync** — Off by default. Friends with Among Visual in the same online lobby see each other's look, colors, tag, preset status and salutes through public MQTT brokers (`broker.emqx.io` / `broker.hivemq.com`, TLS 1.2).
- **🌨️ Space & Winter Atmosphere** — Snow on the floor of the map with footprints that slowly melt (in a match only your own prints last), falling snow, stars, petals and sparks, garlands and snow caps, five vibes (*Winter*, *Sunset*, *Cyber*, *Neon Space*, *Cozy*), brightness, contrast, saturation, glow and vignette. The filters never lift the black of the shadows. Camera zoom works **in Lobby / Freeplay only**.
- **🎆 Salutes & Photo Mode** — Fireworks or confetti on a key or after a win, clean frame without HUD, optional 21:9 bars, frame copy to the clipboard.
- **🪟 Liquid Glass Menu & HUD** — `860×640` glass menu with six tabs, 15 palettes plus a custom two-color gradient for each accessory, FPS / clock / lobby timer / sync widgets, a decorative crosshair.
- **💾 Configs & Share Codes** — Named INI profiles written atomically, plus one-line `AMONG-1-...` look codes.
- **🧹 No Third-Party Libraries & Clean Detach** — C++17 on Win32, GDI+, D3D11, HLSL, Schannel and Windows CNG. Everything changed in the game is remembered and put back.

> [!TIP]
> The in-game menu and launcher UI are in **Russian**.

---

<a id="quick-start"></a>
## 🚀 Quick Start & Usage

1. Download **`AmongVisual.zip`** from [Releases](https://github.com/MultiVisual/among-visual/releases/latest) and extract both **`AmongVisual.exe`** and **`AmongVisual.dll`** into the same folder.
2. Launch **Among Us** via Steam.
3. Run **`AmongVisual.exe`** and press **Подключить к игре** (Connect).
4. Tap **Right Shift** in-game to open or close the Liquid Glass menu.

| Control | Action |
| :--- | :--- |
| **Right Shift** (tap) | Open or close the menu |
| **F6** | Photo mode |
| **F7** | Launch a salute |
| **F8** | Copy a clean frame to the clipboard |
| **Mouse wheel** | Camera zoom, Lobby / Freeplay only, when zoom is on |
| **Вычистить** / close the launcher | Restore the game state and detach |

All four keys can be rebound in the menu. Keep the launcher open while you play: the mod leaves the game together with it.

<details>
<summary><b>📁 Data, Configs, Logs & Sync Privacy</b></summary>

All settings, configs, and logs are stored in `%AppData%\MultiVisuals\AmongVisual`:

| Path | Contents |
| :--- | :--- |
| `AmongVisual.ini` | Current settings (written atomically via temp file) |
| `AmongVisual.log` | Runtime log — check here first if anything breaks |
| `configs\` | Named saved profiles |

**Privacy & Fair-Play (MQTT Visual Sync):**
- **Sent:** the cosmetic look (accessories, colors, pet, trail, tag, preset status, salute counter) and a SHA-256 fingerprint of your per-lobby player number. The broker topic is derived from a SHA-256 hash of the lobby code.
- **Never sent:** chat, roles, coordinates, nickname, logins, email, SteamID, FriendCode or the lobby code itself. As with any connection, the broker sees your IP address.
- **Limits:** packets are encrypted (AES-256) and signed (HMAC-SHA256), but the key is derived from the lobby code and the code is short. This keeps out casual observers; a determined one can guess the code, and anyone who knows it can read or forge looks in that lobby. Don't put anything personal in the tag.
- Remote looks appear **only** on players the game itself is rendering for you. Players hidden by walls, darkness, vents or camouflage get nothing, and the living never see ghosts.

</details>

---

<a id="build"></a>
## 🛠️ Build from Source

Requires **Visual Studio** (Community or Build Tools) with the **Desktop development with C++** workload and Windows SDK.

```bat
:: Build AmongVisual.exe and AmongVisual.dll into out\
build.bat

:: Build, then run every test and refresh the screenshots in docs\
build.bat test

:: Or one by one
out\test.exe engine "C:\Program Files (x86)\Steam\steamapps\common\Among Us"
out\test.exe net
out\test.exe configs .\tmp_shots
out\test.exe overlay .\tmp_shots
out\test.exe menu .\docs
out\launcher_test.exe .\docs

:: Optional, needs internet: two fake clients through the public brokers
out\test.exe live
```

---

<a id="architecture"></a>
## 🧠 Architecture

The menu is a separate layered window, so its text stays crisp at any resolution. Cosmetics and HUD are drawn inside the game's **Direct3D 11** frame. The launcher owns the network and talks to the module through shared memory (`Local\AmongVisual_net1_<pid>`), so no sockets are opened inside the game.

The code is in `src/`:

| Files | Role |
| :--- | :--- |
| `launcher.cpp`, `net_host.cpp`, `net_crypto.cpp` | Launcher window, connect / disconnect, TLS + MQTT, encryption |
| `main.cpp` | Module entry, hotkeys, clean detach |
| `engine.cpp`, `il2cpp.h`, `scene.h` | Finds IL2CPP symbols by name, reads the visible scene, restores the game |
| `others.cpp`, `net_link.h` | Game side of the sync, shared memory |
| `look.cpp`, `codes.cpp`, `configs.cpp` | Look packet, `AMONG-1` codes, settings and profiles |
| `world.cpp` | Wardrobe at the right depth, snow and footprints as temporary objects of the scene |
| `cosmetics.cpp`, `solid.h`, `texture.cpp`, `paint.h` | 3D models and materials: accessories, trails, pets, salutes |
| `overlay.cpp`, `overlay.hlsl`, `filter.hlsl` | Present hook, weather, HUD, color grading |
| `menu.cpp`, `preview.h`, `canvas.h`, `widgets.h`, `theme.h`, `measure.h` | Menu and the MultiVisual design system |
| `skin.cpp` | The seven character skins: picks the animation and the frame |
| `test.cpp` | Tests and screenshots |

Other folders: `models/` holds the skin sprite sheets, `blender/` the light models and the script that renders them, `shared/` the palettes and the icon map, `docs/` the screenshots and design notes.

If a game update removes a symbol, it is written to `AmongVisual.log` and only the feature that needs it turns off.

---

<a id="community"></a>
## 🌐 Links & Community

<div align="center">

[![Discord](https://img.shields.io/badge/Discord-Multi_Visual-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/PhByFpv6pc)
[![MultiVisual Profile](https://img.shields.io/badge/MultiVisual-GitHub_Profile-181717?style=for-the-badge&logo=github)](https://github.com/MultiVisual)
[![Changelog](https://img.shields.io/badge/Changelog-Read_Notes-FFB03A?style=for-the-badge&logo=readthedocs&logoColor=111216)](CHANGELOG.md)
[![Report Bug](https://img.shields.io/badge/Issues-Report_Bug-E60039?style=for-the-badge&logo=github)](https://github.com/MultiVisual/among-visual/issues/new)
[![Third-Party](https://img.shields.io/badge/Credits-Third--Party-1E1F26?style=for-the-badge)](THIRD-PARTY.md)

</div>

---

<div align="center">
  <sub>Unofficial fan project — not affiliated with or endorsed by Innersloth. Icons: Font Awesome 5 Free Solid (SIL OFL 1.1).</sub>
</div>
