# Campaign checklist

Updated December 17, 2026. Windows build 20261217_192837 runs the Blueprint campaign. The optional native target is tested separately.

## Verified in Unreal Editor

- [x] [Thirteen Blueprints and the enemy StateTree compiled](ProductionCompileVerification.json).
- [x] [Movement, rifle fire, reload, armor, medikit, death and restart](FinalPlayerVerification.json) passed with injected player input and controlled damage.
- [x] [AI sight and live shots](LiveEnemyCombatVerification.json) worked in an open lane. A wall blocked detection and damage.
- [x] [Accelerated campaign test](KitCampaignVerification.json) counted 15, 25 and 35 regular enemies, three waves per map, loadout transfer, equipment sockets, four boss phases, two reinforcements, victory and completed saving. This test used invulnerability, teleports and scripted damage.
- [x] [Field checkpoint test](FieldCheckpointVerification.json) restored inventory, objectives and remaining loot after two restarts in an earlier pass.

## Windows and C++

- [x] The material commandlet verified 18 assets for instanced rendering. The replacement Windows archive passed AutomationTool with exit code 0.
- [x] Launch without a map override loaded Urban Strike, ticked for ten seconds and exited with code 0 and no Blueprint runtime errors.
- [x] [Three direct map runs](WindowsValidation.md) accepted the Confirm event without material fallback warnings. Samples were stationary and capped at 60 FPS.
- [x] A clean native Win64 Development game build passed all 17 actions using -CheckGame. Source files matched the build snapshot.
- [ ] Native editor build requires the missing .NET Framework SDK for SwarmInterface. Native reload cover, equipped-slot persistence and swap guards need runtime tests.

## Remaining production work

- [ ] Full manual campaign and boss playthrough, combat profiling, difficulty tuning and extended save testing.
- [ ] Replace remaining blockouts, complete requested environments, military animation sets, weapon variety and unique boss art.
- [ ] True prone collision and animation, EQS cover selection and full weather collision.
- [ ] Review surface-specific sounds and effects in play. Finish inventory icons, accessibility and interface polish.
