# Windows campaign validation

Build 20261217_192837 uses Epic's prebuilt UnrealGame development runtime, DX11, and the saved Blueprint gameplay. Unreal AutomationTool returned 0.

The launcher opened each cooked map independently with a fresh save directory. Unreal invoked the player's Confirm event, rendered offscreen at a requested 1280 by 720 with a 60 FPS cap, and exited without engine errors. No missing instancing shader warnings appeared. Each CSV sample excludes the first 180 frames. The stationary opening view does not cover heavy combat, map travel or the boss encounter.

| Map | Frames | Seconds | Mean FPS | 95th percentile frame time (ms) | Frames over 33.33 ms |
|---|---:|---:|---:|---:|---:|
| UrbanStrike | 1321 | 22.03 | 59.95 | 16.74 | 0 |
| DarkForest | 1321 | 22.03 | 59.96 | 16.75 | 0 |
| FinalStand | 1321 | 22.03 | 59.96 | 16.74 | 0 |

The [editor campaign regression](KitCampaignVerification.json) accelerated encounters, teleported to objectives, protected the player and applied scripted damage. It verified the 15, 25 and 35 enemy totals, inventory transfer, equipment sockets, boss phase thresholds, two reinforcements, victory and the completed save. Independent [player](FinalPlayerVerification.json) and [live AI](LiveEnemyCombatVerification.json) checks exercised movement, fire, reload, damage, medical use, restart and obstructed sight lines.

Review individual run summaries in [city](Run_UrbanStrike.json), [jungle](Run_DarkForest.json) and [fortress](Run_FinalStand.json). Warning counts are included. Direct entry into later maps can try to load absent checkpoint files. The profiler toolset registration warning is separate from the CSV profiler used here.
