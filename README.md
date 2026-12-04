# Bedrock OptiFine Zoom
This is NOT AN ADDON/BEHAVIOR PACK

![Hold C to zoom in, then release to zoom out](docs/zoom-demo.gif)

Hold **C** to zoom in. Let go to zoom back out.

Tested on **Minecraft for Windows 1.26.65.1**. Other builds can work if they use the same game code for zoom.

## Install (Requires reshade, add-on doesn't mean resource/behavior pack)

1. [Download **BedrockHoldZoom.addon64**](https://github.com/spangblop/bedrock-hold-zoom/raw/refs/heads/main/dist/BedrockHoldZoom.addon64).
2. In Minecraft, press **Home** to open ReShade. Click **Add-ons** and open the folder shown next to **Add-on search path** in File Explorer. If it says `.\`, use **Settings → Open base folder in explorer**.
3. Close Minecraft, drop the downloaded file into that folder, and reopen the game. Jump into a world and hold **C**.

## Need ReShade?

Grab [**ReShade 6.8.0 with full add-on support**](https://reshade.me/#download). Needs to be with full add-on support, normal reshade won't work. Run it with Minecraft closed, pick **Minecraft for Windows**, and choose **DirectX 10/11/12**. If Minecraft doesn't show up, use **Browse** to pick `Minecraft.Windows.exe` from the game's **Content** folder.

Want to remove zoom? Close Minecraft and take `BedrockHoldZoom.addon64` out of the add-on folder.

<details>
<summary>Build from source</summary>

From the Visual Studio 2022 x64 Native Tools Command Prompt, run `build.cmd "C:\path\to\reshade\include"` with the [ReShade 6.8.0 SDK](https://github.com/crosire/reshade/tree/v6.8.0/include). Find the result in `build`.

</details>
