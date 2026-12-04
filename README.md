# Bedrock Hold Zoom

Hold **C** in gameplay to ease the native camera to **30° FOV**. Release C to ease back to your previous FOV. Each transition takes about 150 ms. Opening a menu or losing focus restores the original view immediately.

## Requirements

- **Minecraft for Windows (Bedrock) retail 1.26.65.1 x64** using Direct3D 12. The add-on checks the SHA-256 of `Minecraft.Windows.exe` and keeps zoom disabled on other builds.
- **ReShade 6.8.0 with full add-on support**. If you already have it working in Minecraft, reuse your installation. Otherwise, download the full add-on build, select **Minecraft for Windows** in setup, and select **DirectX 10/11/12**. [Official ReShade download](https://reshade.me/#download)

## Install

1. Download [BedrockHoldZoom.addon64](dist/BedrockHoldZoom.addon64) using GitHub's **Download raw file** button. Keep the `.addon64` extension.
2. Close Minecraft. Open the game's active **ReShade.ini** and look for `AddonPath` under `[ADDON]`. Copy the add-on into that directory. When `AddonPath` is absent, use the directory containing ReShade's loader and active INI. On this Bedrock build ReShade can load as `d3d12.dll`. Keep your existing preset, effects, and other add-ons.
3. If you already use the combined **BedrockTerrainHotkey.addon64** that provides C zoom along with F6 and F7, use only one of the two add-ons. Moving the combined add-on out of ReShade's add-on folder also removes its F6 and F7 features from that session.
4. Launch Minecraft normally. Open ReShade's **Add-ons** tab and look for **Bedrock Hold Zoom**. In an offline world, hold C and release it. Use a starting FOV above 30° so the change is visible. Hold C again and open inventory to check immediate restoration.

## Troubleshoot or remove

- In `ReShade.log`, search for `HOLD_ZOOM_READY` to confirm the window hooks are active. `HOLD_ZOOM_UNSUPPORTED` means the main executable failed the version check. A future Bedrock build needs a verified source update and rebuild.
- If the add-on is missing from the Add-ons tab, check the effective `AddonPath`, file extension, and ReShade edition. If Windows reports a missing MSVC runtime, install the x64 Visual C++ Redistributable. [Microsoft download](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist)
- To remove zoom, close Minecraft and move `BedrockHoldZoom.addon64` out of the add-on directory.

## Build from source

Open an **x64 Native Tools Command Prompt for Visual Studio 2022** with the C++ desktop workload. Download or clone the ReShade 6.8.0 source and pass its `include` directory to the script. The output is `build\BedrockHoldZoom.addon64`. [ReShade SDK source](https://github.com/crosire/reshade/tree/v6.8.0/include)

```bat
build.cmd "C:\path\to\reshade\include"
```
