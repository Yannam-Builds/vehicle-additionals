# Asphalt Everywhere

Makes dirt, gravel, mud, grass and sand drive more like asphalt in GTA VI story mode on SHADDER. It reuses the game's tarmac settings for 127 surfaces and applies each tyre's road settings off-road across 28 car tyre profiles.

Tested in SHADDER v10 with the Xbox Series 1.0.2.1 build. The override applies to traffic as well. Garage scores and terrain geometry are outside its scope.

## Install on Windows

1. Close the game.
2. Install Python 3 and extract the [ViceRPF v0.3.4 Windows x64 release](https://github.com/0x000NULL/vicerpf/releases/tag/v0.3.4). Keep its loader DLL beside its executable.
3. Download this repository and open PowerShell in the extracted folder.
4. Replace the three paths below with yours and run the command.

```powershell
py -3 .\asphalt_everywhere.py install --shadder 'D:\SHADDER' --game 'D:\GTA VI Xbox' --vicerpf 'D:\ViceRPF\vicerpf.exe'
```

Launch SHADDER normally. The archive override loads automatically. If you have Grip Assist installed, leave it disabled to get the handling from this mod alone.

The installer builds the archive locally from your game files and puts the override in `engine/mods/rpf`. It refuses to overwrite an existing `common.rpf` override or ViceRPF loader. ViceRPF reports a signature note for the generated archive, which is expected for repacked files.

## Uninstall

Close the game and run the command below with your SHADDER path. This removes the files created by the installer after checking their hashes.

```powershell
py -3 .\asphalt_everywhere.py remove --shadder 'D:\SHADDER'
```

Archive support and loader by [ViceRPF](https://github.com/0x000NULL/vicerpf).
