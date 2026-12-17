# OPERATION: LAST SURVIVOR

A single-player third-person survival shooter built in Unreal Engine 5.9. Fight through three operations, carry your supplies between maps and defeat TITAN OMEGA.

**Repository scope** - This is a source-only checkout. It contains the optional C++ implementation, targets and build script. The playable campaign uses local Blueprint assets. A clone alone lacks the maps, character assets, Blueprints and project configuration required to play. The Windows archive is distributed separately from Git.

## Play the campaign

- **Windows archive** - Keep the entire Windows directory together and launch MyProject.exe.
- **Full editor workspace** - Open MyProject.uproject in UE 5.9. Load /Game/LastSurvivor/Maps/UrbanStrike if needed, click **Play** and press **Enter**.

Clear three waves per map. Approach the green extraction marker and press **F**. In Final Stand this starts the boss encounter. Move out of marked strikes and use recovery windows to attack.

| Operation | Location | Regular enemies | Active limit |
|---|---|---:|---:|
| Urban Strike | Abandoned military city | 15 | 4 |
| Dark Forest | Tropical outpost | 25 | 5 |
| Final Stand | Frozen fortress | 35 | 6 |

TITAN OMEGA starts with 5,000 health and 500 armor. Phase changes occur at 3,750, 2,500 and 1,250 health. Reinforcements are separate from the 75 regular enemies.

## Controls

| Keys | Action |
|---|---|
| WASD / mouse | Move / look |
| Left / right mouse | Fire / aim |
| Left Shift / Space / C | Sprint / jump / crouch |
| 1 / 2 / 3 | Primary / secondary / sidearm |
| R / H | Reload / use medikit |
| F | Collect, swap at a weapon cache or extract |
| Tab / Escape | Inventory / pause |
| Enter / F9 | Confirm / continue from the main menu |
| N while paused / M in the pause menu | Restart / return to menu |

Healing takes three seconds. Damage or sprinting interrupts it. Switch between the rifle, SMG, shotgun, sniper rifle, pistol and LMG at weapon caches. Automatic fire is available on the rifle, SMG and LMG.

Starting a new campaign replaces the active checkpoint. Restart restores the latest round or safe field checkpoint. The Blueprint campaign uses the LastSurvivorBP slot, separate from the native LastSurvivorCampaign slot.

## Development

The [native module](Source/LastSurvivor) separates [campaign flow](Source/LastSurvivor/SurvivorCampaign.cpp), [movement and weapons](Source/LastSurvivor/SurvivorFighter.cpp), [enemy behavior](Source/LastSurvivor/SurvivorEnemy.cpp) and [HUD](Source/LastSurvivor/SurvivorHUD.cpp). The active Blueprint campaign has its own implementation. See the [architecture guide](Docs/ARCHITECTURE.md).

Install UE 5.9, Visual Studio 2022 C++ Build Tools and the Windows SDK. Close Unreal before compiling on memory-constrained machines. To check a source-only clone, run this command from PowerShell with your engine path.

~~~powershell
.\Build-LastSurvivor.ps1 -EngineRoot 'D:\Epic Games\UE_5.9' -CheckGame
~~~

This compiles and links a Development game target under Saved/Checks. It leaves project startup unchanged and produces an uncooked binary. Each run uses a fresh directory.

For editor development, use a separate copy of the complete project and install the .NET Framework SDK required by SwarmInterface. Run the following command.

~~~powershell
.\Build-LastSurvivor.ps1 -EngineRoot 'D:\Epic Games\UE_5.9'
~~~

A successful editor build enables the native module and switches the default game mode. Skip this step to play the Blueprint campaign.

## Verification and limits

The [accelerated editor test](Docs/KitCampaignVerification.json) used teleports, player protection and scripted damage. It checked wave totals, inventory transfer, boss phases, victory and the completed save. Separate tests exercised [player input and restart](Docs/FinalPlayerVerification.json) and [live AI fire and wall occlusion](Docs/LiveEnemyCombatVerification.json).

This is a campaign alpha. Maps combine scanned scenery with blockout geometry. True prone movement, production art, full balance testing and sustained combat profiling remain open.


See the [implementation checklist](Docs/FINAL-CHECKLIST.md) and [Windows map profiles](Docs/WindowsValidation.md). The December 17 Windows build passed standalone startup and three direct map checks. The native Win64 game target compiled separately. The editor target still requires the .NET Framework SDK on the build machine.
