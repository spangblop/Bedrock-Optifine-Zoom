# Bedrock OptiFine Zoom
This is NOT AN ADDON/BEHAVIOR PACK

![Hold C to zoom in, then release to zoom out](docs/zoom-demo.gif)

Hold **C** to zoom in and let go to zoom back out.

Tested on **Minecraft for Windows 26.65**. Other builds will work if they use the same game code for zoom.

## Install (Requires reshade, add-on doesn't mean resource/behavior pack)

1. [Download **BedrockHoldZoom.addon64**](https://github.com/spangblop/bedrock-hold-zoom/raw/refs/heads/main/dist/BedrockHoldZoom.addon64).
2. In Minecraft, open ReShade (with "home" key by default). Click **Add-ons** and open the file path/folder shown next to **Add-on search path** in File Explorer and drop the downloaded file into it. (If file path is empty '.\\', use **Settings → Open base folder in explorer** and put file there)
3. Restart Minecraft, If done correctly "c" should zoom your camera like optifine in any world. (Including Servers)

## Change the zoom

Open ReShade and click the **Zoom Settings** tab. Use the **Zoom FOV** slider or click the key button and press the key you want.

**Zoom duration** controls both directions. Set it to **0 ms** for an instant snap, keep **150 ms** for the original feel, or go higher for a slower zoom. Ctrl+click the slider to type a number.

## Need ReShade?

Grab [**ReShade 6.8.0 with full add-on support**](https://reshade.me/#download). Needs to be with full add-on support, normal reshade won't work. Run it with Minecraft closed, pick **Minecraft for Windows**, and choose **DirectX 10/11/12**. If Minecraft doesn't show up, use **Browse** to pick `Minecraft.Windows.exe` from the game's **Content** folder.

Close Minecraft and take `BedrockHoldZoom.addon64` out of the add-on folder to remove zoom.

<details>
<summary>Build from source</summary>

From the Visual Studio 2022 x64 Native Tools Command Prompt, run `build.cmd "C:\path\to\reshade\include" "C:\path\to\imgui"` with the [ReShade 6.8.0 SDK](https://github.com/crosire/reshade/tree/v6.8.0/include) and [Dear ImGui 1.92.5 headers](https://github.com/ocornut/imgui/tree/v1.92.5). Find the result in `build`.

</details>
