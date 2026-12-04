# Bedrock Hold Zoom

Hold **C** while playing to zoom in smoothly. Let go to return to your usual view.

**Works with Minecraft for Windows (Bedrock) 1.26.65.1.** You'll need ReShade 6.8.0 with full add-on support.

## Install

If you already use the Minecraft debug add-on that gives you **F6** terrain wireframe and **F7** entity wireframe, try **C** first. That setup already includes zoom.

1. [**Download the zoom add-on**](https://github.com/spangblop/bedrock-hold-zoom/raw/refs/heads/main/dist/BedrockHoldZoom.addon64). The file is called `BedrockHoldZoom.addon64`. If GitHub asks you to sign in, use the account that was invited to this private repository.
2. If you already have ReShade with full add-on support in Minecraft, go to step 3. Otherwise, follow [Set up ReShade](#set-up-reshade) below, then come back here.
3. Open Minecraft and press **Home** to open ReShade. If you changed that key, use your usual ReShade key. Click **Add-ons** and look for **Add-on search path** at the top.
   - If it shows a full folder path, paste that path into the address bar in File Explorer and press **Enter**.
   - If it shows `.\` or is empty, click **Settings → Open base folder in explorer**. If it shows a short path such as `.\Addons`, open that folder inside the base folder.
4. Keep the folder window open and close Minecraft. Copy `BedrockHoldZoom.addon64` from **Downloads** into that folder.
5. Open Minecraft again, enter a world, and hold **C**. Your view should zoom in, then return to normal when you let go.

## Set up ReShade

1. Get **ReShade 6.8.0 with full add-on support** from the [official ReShade download page](https://reshade.me/#download). Look for the download button that includes those words.
2. Close Minecraft and run the ReShade installer. Select **Minecraft for Windows**. If it isn't listed, click **Browse** and select `Minecraft.Windows.exe` from the game's installation folder. If you installed through the Xbox app, open the game's **Manage → Files → Browse** to find the install folder and look inside **Content**.
3. Select **DirectX 10/11/12** and finish setup. Return to [Install](#install) to copy in the zoom file.

## If C does nothing

- Check that your game is **Minecraft for Windows 1.26.65.1**. This download switches itself off on other builds.
- Open ReShade and look for **Bedrock Hold Zoom** in **Add-ons**. If it's missing, check that the file is in the folder from step 3 and still ends in `.addon64`. If ReShade says it has limited add-on support, use the installer linked above.
- Test while you're in a world with the ReShade menu closed.

To remove zoom, close Minecraft and take `BedrockHoldZoom.addon64` out of the folder where you copied it.

<details>
<summary>Build and diagnostic details</summary>

The add-on targets the x64 retail executable and checks its SHA-256 before enabling zoom. It eases to a 30° field of view and back in about 150 ms each way. Opening a game menu or switching away restores the previous view immediately.

In `ReShade.log`, `HOLD_ZOOM_READY` means the add-on is ready and `HOLD_ZOOM_UNSUPPORTED` means the executable failed the version check. If Windows reports a missing Visual C++ runtime, install the [x64 Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist).

To build it, open an **x64 Native Tools Command Prompt for Visual Studio 2022** with the C++ desktop workload. Pass the [ReShade 6.8.0 SDK include directory](https://github.com/crosire/reshade/tree/v6.8.0/include) to the script. The output is `build\BedrockHoldZoom.addon64`.

```bat
build.cmd "C:\path\to\reshade\include"
```

</details>
