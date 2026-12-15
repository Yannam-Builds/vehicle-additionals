# Vehicle Additionals for SHADDER

An offline story-mode add-on for SHADDER v10 with the Xbox Series 1.0.2.1 build. The optional Asphalt Everywhere archive override is also available on its own.

| Control | Effect |
| --- | --- |
| Grip Assist | Separate asphalt and off-road slip correction sliders |
| Heavy Car | Protects your current car and carries speed through impacts |
| Collision Drama | Adjusts horizontal impact strength. 5 is the original response |
| Brake Assist | Extra braking with LT or S while driving forward |
| Walk on Water | Surface support on foot. Use WASD or the left stick |
| Drive on Water | Surface support with throttle and steering |
| Loose Terrain Boost | Live friction and power adjustments for your current car |
| Asphalt Everywhere | Full terrain and tyre override. Changes apply at the next launch |

## Install the add-on

1. Close SHADDER and make sure Kerosene and ViceHook are already installed and working.
2. Download `Vehicle-Additionals-v1.5.0.zip` from [Releases](https://github.com/Yannam-Builds/asphalt-everywhere/releases).
3. Extract `VehicleAdditionals.asi` into `SHADDER\engine\mods`. If upgrading from the old Grip Assist add-on, move `GripAssist.asi` out of that folder.
4. Launch SHADDER and open **F5 ? Addons ? Vehicle Additionals**.

The water features passed simulated surface checks and are awaiting in-game verification. Remove `VehicleAdditionals.asi` with the game closed to uninstall the add-on.

## Optional Asphalt Everywhere override

The archive gives 127 terrain surfaces tarmac-like physics and applies road settings off-road across 28 car tyre profiles. It affects traffic as well and loads at game startup.

1. Close the game.
2. Install Python 3 and extract [ViceRPF v0.3.4 for Windows x64](https://github.com/0x000NULL/vicerpf/releases/tag/v0.3.4). Keep its loader DLL beside its executable.
3. Open PowerShell in this repository. Replace the three example paths and run the command below.

```powershell
py -3 .\asphalt_everywhere.py install --shadder 'D:\SHADDER' --game 'D:\GTA VI Xbox' --vicerpf 'D:\ViceRPF\vicerpf.exe'
```

The installer builds the archive from your local game files and installs it under `engine/mods/rpf`. It protects existing archive overrides and loader copies. ViceRPF reports a signature note for the repacked archive.

The add-on can schedule the archive on or off from its menu. Restart SHADDER after changing the setting. To remove the archive and its loader, close SHADDER and run the command below.

```powershell
py -3 .\asphalt_everywhere.py remove --shadder 'D:\SHADDER'
```

## Build from source

Use Visual Studio Build Tools with the C++ x64 toolset and Windows SDK. Set `KEROSENE_SOURCE` to a Kerosene checkout containing `include/kerosene_addon.h` and `sdk/vicehook`, then run `addon\build_grip.cmd`. The output is `addon\build\VehicleAdditionals.asi`. The local SDK checkout used for v1.5.0 was at revision `ceb9154eab26385e9837bc8ff809ce5fcecc3049`.

Archive support and loader by [ViceRPF](https://github.com/0x000NULL/vicerpf).
