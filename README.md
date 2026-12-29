<p align="center">
  <img src="docs/phasmophobia-header.jpg" alt="Phasmophobia" width="560">
</p>

<h1 align="center">PhasBypass-Reloaded</h1>

<p align="center">
  <strong>Play Phasmophobia with mods — without the checks that crash it.</strong><br>
  <sub>Compatibility proxy for Unity 6 / IL2CPP · Windows x64</sub>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Phasmophobia-0.21.0.1-red?style=flat-square" alt="Phasmophobia 0.21.0.1">
  <img src="https://img.shields.io/badge/Unity-6000.0.71f1-black?style=flat-square&logo=unity" alt="Unity 6000.0.71f1">
  <img src="https://img.shields.io/badge/Module-1.0.2-green?style=flat-square" alt="Module 1.0.2">
  <img src="https://img.shields.io/badge/Architecture-x64-blue?style=flat-square" alt="Windows x64">
  <img src="https://img.shields.io/badge/License-MIT-green?style=flat-square" alt="MIT License">
</p>

<p align="center">
  <a href="dist/winhttp.dll">
    <img src="https://img.shields.io/badge/Download-winhttp.dll-red?style=for-the-badge&logo=windows&logoColor=white" alt="Download winhttp.dll">
  </a>
</p>

## What it does

- Lets **Phasmophobia** launch with **MelonLoader** or **BepInEx / LynxLoader**.
- Stops the mod-detection checks that cause crashes and forced exits.
- Keeps **Vivox / Unity Gaming Services** loading correctly.
- Does not create `bypass-log.txt` — logging is off by default.

## Verified versions

| | |
|---|---|
| **Game** | Phasmophobia **0.21.0.1** |
| **Engine** | Unity **6000.0.71f1** · IL2CPP · x64 |
| **Module** | PhasBypass-Reloaded **1.0.2** |
| **Tested loaders** | MelonLoader **0.7.2** · BepInEx **6.0.0-be.794** / LynxLoader |
| **Logging** | Disabled by default |

## In game

<p align="center">
  <img src="docs/main-menu.webp" alt="Phasmophobia main menu running with PhasBypass-Reloaded" width="800">
</p>

## Installation

1. Close Phasmophobia.
2. Install a supported loader on `version.dll` — **MelonLoader 0.7.2** or **BepInEx 6 / LynxLoader**.
3. Copy `dist\winhttp.dll` into the Phasmophobia folder and launch the game.

Using **LYNX**? The bypass is already included in the loader package.

To remove the module, close the game and delete `winhttp.dll`.

## Good to know

- Only the verified **0.21.0.1** build is supported. `0.21.1.0` has not been verified.
- The in-game quit option is suppressed for the whole session — close the window or press **Alt+F4**.
- Intended for local use. Using mods in online sessions may violate the game's rules.

## Credits

Independent rework of the original **PhasBypass 0.4** idea. Uses **MinHook 1.3.4**.
Not affiliated with Kinetic Games or Unity.

## License

MIT © 2026 fezya011 — see [LICENSE](LICENSE).

MinHook is included under its own license — [third_party/minhook/LICENSE.txt](third_party/minhook/LICENSE.txt).
