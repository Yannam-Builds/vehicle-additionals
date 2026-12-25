<p align="center">
  <img src=".github/assets/vehicle-additionals.svg" width="100%" alt="Vehicle Additionals for Kerosene and SHADDER">
</p>

<p align="center">
  <a href="https://github.com/Yannam-Builds/vehicle-additionals/releases/download/v0.1.0/Vehicle-Additionals-v0.1.0.zip"><img src="https://img.shields.io/badge/Download-v0.1.0-ff532a?style=for-the-badge" alt="Download Vehicle Additionals v0.1.0"></a>
  <a href="https://github.com/Yannam-Builds/vehicle-additionals/releases"><img src="https://img.shields.io/github/downloads/Yannam-Builds/vehicle-additionals/total?label=downloads&amp;color=ff532a&amp;style=for-the-badge" alt="Total release downloads"></a>
</p>

<p align="center">
  <b>Windows x64 &nbsp; / &nbsp; SHADDER v10 &nbsp; / &nbsp; Offline story mode</b><br>
  <a href="#install">Install</a> &nbsp; · &nbsp; <a href="#controls">Controls</a> &nbsp; · &nbsp; <a href="#troubleshooting">Troubleshooting</a>
</p>

Tune how your car grips, brakes and reacts to a hit from one page in Kerosene. The driving assists apply live. The optional Asphalt Everywhere archive takes effect after a full restart of SHADDER.

> [!NOTE]
> This is still a work in progress. It’s a little rough around the edges, especially when different cars hit the same object. I’m still tuning it. If something feels off, [open an issue](https://github.com/Yannam-Builds/vehicle-additionals/issues) with the car, your settings and what happened.

## Install

You’ll need **SHADDER v10** with the Xbox Series 1.0.2.1 build. The add-on checks for game build `1794606036`.

**Kerosene already working?** Skip to step 2. Keep your existing loader and settings.

### 1. Set up Kerosene and ViceHook

Close SHADDER. Download [Kerosene 0.12.1-alpha for LARP](https://github.com/ACDevkit/Kerosene/releases/download/v0.12.1-alpha/Kerosene-0.12.1-alpha-larp.zip). This package includes ViceHook 0.3.3 and the loader used in this setup.

- Copy `bin\xinput1_4.dll` into `SHADDER\engine\`.
- Copy the **contents** of the ZIP’s `mods` folder into `SHADDER\engine\mods\`. Keep the entire `Kerosene` folder together.
- Back up any existing files with the same names before replacing them. Keep only one copy of each plugin active.

### 2. Add Vehicle Additionals

With SHADDER closed, extract [VehicleAdditionals.asi from the release ZIP](https://github.com/Yannam-Builds/vehicle-additionals/releases/download/v0.1.0/Vehicle-Additionals-v0.1.0.zip) beside `Kerosene.asi`. Move the old `GripAssist.asi` out of the mods folder if you have it.

```text
SHADDER/
└── engine/
    ├── xinput1_4.dll
    └── mods/
        ├── Kerosene/
        ├── Kerosene.asi
        ├── ViceHook.dll
        └── VehicleAdditionals.asi
```

### 3. Open the menu

Launch SHADDER, load story mode and press <kbd>F7</kbd> → **Addons** → **Vehicle Additionals**. On a laptop, try <kbd>Fn</kbd> + <kbd>F7</kbd>. If Kerosene shows a different key at startup, use that key.

## Controls

| Setting | What it changes |
| --- | --- |
| **Grip Assist** | Adjust the asphalt and off-road sliders independently to reduce sideways slip. |
| **Adaptive downforce** | Set strength from 0 to 10. Downforce increases with speed, sliding and braking while all wheels are grounded. |
| **Heavy Car** | Protect your car and carry speed through impacts with vehicles and movable props. Driver protection switches on automatically. |
| **Driver protection** | Suppress ejection and restore recent health loss after a detected collision. If a crash throws you out, the add-on tries to return you to the empty driver’s seat. |
| **Custom weight** | Turn on Heavy Car first. Set collision weight from 1× to 50× to simulate inertia during impacts. This leaves the car’s base mass unchanged. |
| **Collision drama** | Control the horizontal push. Start at 5. Set it to 0 for protection only. |
| **Brake Assist** | Hold <kbd>S</kbd> or the left trigger while moving forward for extra braking. |
| **Loose terrain boost** | Increase friction and power on loose surfaces for the car you’re driving. Applies immediately. |
| **Asphalt Everywhere (restart)** | Apply tarmac-like physics to terrain and tyres, including for traffic. Install the optional archive below to enable this switch. Fully quit and reopen SHADDER after switching it on or off. |

### Using Kerosene alongside the add-on

Set Kerosene’s **Grip** to **1×** and **Brake Power** to **Stock** to avoid stacking the effects. Try **Adaptive downforce** at **5/10** and adjust it while driving.

Driver protection is experimental. It checks for health loss during a short window after impact, so fatal hits can still get through and unrelated damage in that window can be restored. Turning Heavy Car off or leaving the driver’s seat releases the restraint.

## Troubleshooting

- **F5 changes the camera.** Check `engine\mods\ViceHook.log` for the Kerosene line ending in “opens the menu”.
- **Menu opens but the add-on is missing.** Check that add-ons are enabled and both ASI files sit directly inside `engine\mods`. Check the game build above.
- **Uninstall.** Close SHADDER and remove only `VehicleAdditionals.asi`. If you installed the optional archive below, remove it separately.

<details>
<summary><b>Optional · Asphalt Everywhere archive</b> — requires a restart</summary>


The archive gives 127 terrain surfaces tarmac-like physics and applies road settings off-road across 28 car tyre profiles. It affects traffic as well and loads at game startup.

1. Close the game.
2. Install Python 3 and extract [ViceRPF v0.3.4 for Windows x64](https://github.com/0x000NULL/vicerpf/releases/tag/v0.3.4). Keep its loader DLL beside its executable.
3. Open PowerShell in this repository. Replace the three example paths and run the command below.

```powershell
py -3 .\asphalt_everywhere.py install --shadder 'D:\SHADDER' --game 'D:\VC Xbox' --vicerpf 'D:\ViceRPF\vicerpf.exe'
```

The installer builds the archive from your local game files and installs it under `engine/mods/rpf`. It protects existing archive overrides and loader copies. ViceRPF reports a signature note for the repacked archive.

In Kerosene, open **Addons → Vehicle Additionals** and set **Asphalt Everywhere (restart)**. Check **Next launch** for the selected mode. Fully quit and relaunch SHADDER to apply the change. Reloading a save keeps the terrain and tyre tables already loaded in memory. To remove the archive and its loader, close SHADDER and run the command below.

```powershell
py -3 .\asphalt_everywhere.py remove --shadder 'D:\SHADDER'
```

</details>

<details>
<summary><b>Build from source</b></summary>


Use Visual Studio Build Tools with the C++ x64 toolset and Windows SDK. Set `KEROSENE_SOURCE` to a Kerosene checkout containing `include/kerosene_addon.h` and `sdk/vicehook`, then run `addon\build_grip.cmd`. The output is `addon\build\VehicleAdditionals.asi`. The local SDK checkout used for v0.1.0 was at revision `ceb9154eab26385e9837bc8ff809ce5fcecc3049`.

Adaptive downforce draws on [Kerosene’s Grip implementation](https://github.com/ACDevkit/Kerosene/blob/v0.12.1-alpha/src/vehicles.cpp) by ACDevkit and Gamen0ut.

Archive support and loader by [ViceRPF](https://github.com/0x000NULL/vicerpf).

</details>
