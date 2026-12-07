# Tamisches Ummerfetzn – Unreal Engine 5.8 port

Port of the Unity 2020.3 project (`tamischesummfetznALL-master`, Easter track) to Unreal.

## Play
- Open `TamischesUmmerfetzn.uproject` (editor starts in `/Game/TU/Maps/Track_Easter`, press Play),
  or play the full flow from `/Game/TU/Maps/StartScene` (menu -> PLAY -> track).
- Controls: W/S or arrows = gas/brake/reverse, A/D = steer, SPACE = handbrake, SHIFT = boost (nitro),
  G = reset car, C = switch camera, R = restart. Gamepad: triggers, left stick, A = boost, B = handbrake.

## What maps to what
| Unity | Unreal |
|---|---|
| RCK `VehicleControl` + WheelColliders | `ATUVehiclePawn` (raycast suspension, same gears/efficiency table/nitro logic) |
| Main Camera parented to car / camera views | SpringArm + camera on the pawn (C cycles views) |
| `Countdown`, `LapTimeManager`, `Restart`, `Play`, `MuteIngame` | `ATURaceGameMode` |
| `PreEndTrigger`, `EndTrigger` | `ATURaceTrigger` |
| `Leaderboard`, `RecordObject`, `VersionCheck`, RestClient/Firebase | `UTULeaderboard` (same Firebase URLs + local save-game fallback) |
| UI canvases | `UTURaceHUD`, `UTUMenuWidget` (built in C++) |
| Terrain (heightmap + splatmap) | `SM_Terrain` + `M_TU_Terrain` (4 splat layers); collision built at load by `ATUTerrain` |
| Tree_2/Tree_4 prefabs | `ATUForest` (instanced meshes + hidden trunk colliders) |

## Regenerating content
`Tools/UnityPort/`:
1. `extract.py --audio` (Python venv with UnityPy/numpy/pillow/miniaudio) reads the Unity project -> `out/`.
2. `ue_build.py assets maps` runs inside Unreal:
   `UnrealEditor-Cmd.exe TamischesUmmerfetzn.uproject -run=pythonscript "-script=<abs path>/ue_build.py assets maps" -userdir=C:/Users/<you>/AppData/Local/TUUserDir/`
   The `-userdir` is needed on this machine: package saves into the project's `Saved/` folder fail
   intermittently ("could not open for writing ... .tmp"), apparently something locks new files there.
3. `-TUAutoDrive` on a `-game` run = headless smoke test (auto throttle, screenshots, trigger teleports).
