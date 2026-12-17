# Technical architecture

The shipping-intended gameplay path is Blueprint-based and independent of Source/LastSurvivor. Gameplay assets live in /Game/LastSurvivor.

| Asset | Responsibility |
|---|---|
| BP_LSPlayer | Input, third-person camera, movement states, health/armor/stamina, weapon execution, inventory, interaction and player audio/weather components |
| BP_LSController | Enhanced Input mapping contexts |
| BP_LSMode | Campaign screens, deployment cameras, encounter director, extraction, travel, round checkpoints, boss spawning and final results |
| BP_LSEnemy | Regular/boss health, archetype tuning, sight/hearing memory, timer-driven navigation/attacks/reload/reposition, boss phases and hazards |
| BP_LSAIController | Native AI Perception sight/hearing listener and player-stimulus callbacks |
| ST_LastSurvivor / BP_LSDecisionTask / BP_LSStateCondition | Seven-state enemy brain; actor-context bindings, conditional transitions and scheduled tactical decision tasks |
| BP_LSArsenal / DA_Arsenal | Configurable six-weapon names, capacities, damage, fire cadence and reload timing |
| BP_LSLoot | Collectible supply representation and item kind |
| BP_LSSave | Round-start inventory, ammunition and campaign statistics persistence |
| BP_LSHUD | Creates WBP_LastSurvivor |
| WBP_LastSurvivor | Menus, HUD, inventory, quality settings, compass, terrain minimap and results |
| ABP_LSCombat / BS_RifleLocomotion | Rifle idle, direction/speed movement blending, inherited jump/land/IK and montage slot |
| NS_WeatherRain / NS_WeatherSnow / NS_Impact | World-space CPU particle effects |

Regular AI decisions run through StateTree tasks at 0.25 seconds. Tactical selection and special boss attacks use longer timers. Native AI Perception handles sight and hearing, while the shot trace determines damage. Enemy death cancels any pending brain startup and stops an initialized brain before reporting the elimination to the director. Player-facing HUD data refreshes at approximately 10 Hz. Its terrain minimap uses pre-rendered textures, avoiding a second runtime scene render. Shared static scenery uses hierarchical instanced mesh groups.

Each map contains encounter, extraction and supply markers, dynamic navigation bounds, static environment geometry and camera-shot actors. A map-specific round number determines the total objective and active enemy cap. Boss reinforcements are excluded from the 75 regular objective count.

The LastSurvivorBP save slot is separate from the dormant native implementation's slot. Transition saves capture inventory/statistics for the next map; restarting restores the latest checkpoint. Safe field checkpoints are allowed between encounters, with no active enemies, and preserve player state, objective counters, position and remaining world loot. A recovery slot and persistent records slot support fallback loading and best scores.

Saved .uasset/.umap files are authoritative. Content/Python/last_survivor_blueprint_graphs.json is a canonical graph snapshot; component templates, defaults and non-graph assets are additional required data. Tools scripts document reproducible authoring and controlled integration checks.

Tools/package_last_survivor.py exports Content and Config into a fresh Windows temporary directory with a short path for the cooker. It enables Enhanced Input, Gameplay StateTree and Niagara in the export, selects the prebuilt UnrealGame target, and archives the three cooked maps under a timestamped Saved/Releases directory. The archive records its package manifest and launcher hash. Build-LastSurvivor.ps1 builds the optional native path.
