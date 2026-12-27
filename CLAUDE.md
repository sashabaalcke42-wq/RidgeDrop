# Ridge Drop

A mountain-bike life sim in Unreal Engine 5.8 (C++ module `RidgeDrop` plus a few Blueprints). The owner is learning
Unreal: explain each step in plain words, work in small testable steps, and give a test procedure after each one.

## Folders

- `Source/RidgeDrop/`: the C++ module.
  - `RidgeBike`: riding physics pawn.
  - `RidgeWheel`: wheel, spokes and rotor.
  - `RidgePart`: base for every bolted-on part (fictional name, maker, weight, wear). `RidgeDrivetrainParts`: bottom
    bracket, crankset, pedals, cassette, derailleur, chain. `RidgeChassisParts`: fork, shock, handlebar, wheel parts.
    Each part keeps its own settings (e.g. `Cassette.Gear`, `Fork.Travel`).
  - `RidgeBikeAssembly`: the visual bike: frame, linkage, fork, coil/air shock, drivetrain (cranks, pedals, our own chain, derailleur, cassette).
  - `RidgeBikeGameMode`.
  - `*Tests.cpp`: automation tests under `RidgeDrop.*`.
- `Content/Maps/Test/`:
  - `L_BikeWorkshop`: the bike on display, used by the Play tests.
  - `L_CppTest`: the riding test map.
- `Content/Maps/L_TestSlope` and `Content/Blueprints/`: the owner's own Blueprint work. Don't change these unless asked.
- `Content/ThirdParty/` and `Reference/`: third-party models and reference photos. Git-ignored: never commit or ship them.
- `Scripts/`:
  - editor Python scripts (`make_*.py`, `import_v10_reference.py`);
  - PowerShell helpers (`check.ps1`, `copy_to_drive.ps1`, `close_test_editor.ps1`).

## Rules

- Fictional brands only: no real logos, text or brand names on models. Name real-product look-alikes generically in code (e.g. "X2-style air").
- Moving parts: set up the pivots and linkage first, then hang visuals on them. Keep the parts on their pivots.
- Real-product references (CAD files, photos) are for measuring only. Never import them into the game.
- The D: drive (`D:\Unreal\Dev\RidgeDrop`) is how the project moves between computers. Only write to it when the owner asks in their own words. Then use `Scripts/copy_to_drive.ps1`.
- Close only Unreal editors that our scripts started (`Scripts/close_test_editor.ps1`), never the owner's.
- Commit after each step that passes all checks. The owner pushes to GitHub from the home PC only.
- A step passes when:
  - it builds;
  - all `RidgeDrop` tests pass, with new tests for new behaviour;
  - Play then Esc logs zero warnings.

## Commands

All of these are run from the project folder.

- Everything at once: `powershell -File Scripts\check.ps1` (add `-Tests RidgeDrop.Assembly` to run only some tests, `-Shots` for screenshots).
- Build: `"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" RidgeDropEditor Win64 Development -Project=<uproject> -WaitMutex`
- Tests: `UnrealEditor-Cmd.exe <uproject> -ExecCmds="Automation RunTests RidgeDrop; Quit" -unattended -nullrhi`
- Editor Python that runs over several frames: `UnrealEditor.exe <uproject> -ExecCmds="py C:/path/script.py"`. The script must end with `unreal.SystemLibrary.quit_editor()`. `-ExecutePythonScript` quits as soon as the script returns.
- If the build fails with "An Application Control policy has blocked this file", Windows Smart App Control is on. It's the owner's setting; ask them, don't change it.

## Status (2026-11-03)

- The home PC works from `C:\Unreal\Dev\RidgeDrop` (copied from D:, engine 5.8.4); GitHub Desktop pushes from there.
- `main` (B5c): the X2-style air shock after comparing with the owner's CAD renders:
  - reservoir in the eyelets' plane, on towers, facing away from the seat tube (`AirReservoirSide = -1`);
  - figure-8 knobs, flat eyelet tabs, thinner gold, 4-section can;
  - real-part diameters (`AirRealSize`: only the lengths scale up to 250 mm), reservoir 45 mm off the body.

  `RidgeDrop.Assembly.AirReservoirClearsTheFrame` sweeps the travel and measures the gaps: 3.1 mm to the frame,
  4.2 mm to the upper link, 2.3 mm to the can.
- Play logs 2 audio warnings on the home PC (sound device at 44.1 kHz, engine at 48 kHz). They are machine-only; the
  owner can set the device to 48000 Hz in Windows sound settings.
- `check.ps1 -Shots` on the home PC: the editor renders slowly behind other windows, so only the first screenshots
  come reliably.

- B6 (drivetrain, 3 Nov): cranks turn on `CrankSpindle` and the pedals stay level (`CrankAngle`). Our own chain:
  112 whole links on a path round the chainring (32T, the model's ring), the cog (`RearCogTeeth`, 11 to 25) and both
  derailleur pulleys. The derailleur sits 5 mm below the chosen cog, and its cage swings to keep the chain length
  (0.7 deg over full travel). The cassette spins with the rear wheel. In test motion the cranks follow the rear wheel's
  spin over the gear ratio. `check.ps1 -Shots` now takes 5 drivetrain shots first; on this PC the shot names can be
  paired with the wrong pictures, so look at the pictures themselves.

- Frame N1 (4 Nov, branch `norco-frame`): our own 150 mm four-bar 29er frame, size M (`URidgeFrame`, fictional
  "Northline Tamarack 150 frame M"), shown by `ARidgeTrailBike` beside the DH bike in L_BikeWorkshop (the DH bike is
  hidden in game). Pivots are estimates from photos, tuned so 15 cm travel = 5.25 cm stroke. Tests: `RidgeDrop.Frame`.
  On the laptop's D: copy the DH bike's reference model does not load in tests, so `RidgeDrop.Assembly` fails there
  (also on untouched main).

- Bike park (27 Dec, branch `bike-park`): `Content/Maps/Park/L_BikePark`, a generated South-Australia-style park with
  a trailhead hub and 8 graded trails (Ridge Road climb, Red Gum Drop DH, Billabong Flow, Stringybark Loop XC,
  Ironbark Tech, three jump lines), about 58,000 plants (`ARidgeScatter`). Built by the scripts in `Scripts/Park`
  (design in Python, meshes in Blender, `make_bike_park.py` in Unreal); generated content goes in `Content/Park`.
  Tests: `RidgeDrop.Park` (a test rider rides every trail; no plant on a riding line), about 30 min.
  Blender vertex colours arrive black in Unreal, so the park meshes carry their colour in UV channels 1 and 2.
  Play starts at the top of Red Gum Drop (the summit). The Sky Gum Lift (`ARidgeBikeLift`) runs from beside the
  trailhead up to the summit: ride into the bottom station and it carries the bike up. Tests: `RidgeDrop.Park.LiftCarriesTheBike`,
  `RidgeDrop.Park.TrailsAreSolid` (every 2 m of every trail has a solid surface, 1 min).
- Talus bike model (27 Dec): the owner's Blender enduro bike (`SourceArt/Bikes/Talus`, imported by
  `Scripts/import_talus_bike.py`) is the visual on the rideable `ARidgeBike` (`URidgeBikeModel`: fork, four-bar rear,
  shock, cranks follow the physics). Wheelbase now 125.3 cm. Test: `RidgeDrop.BikeModel`.

## Next

1. B5c polish (optional): smooth lathe shapes for the shock.
2. Modular parts (owner's idea, 3 Nov): steps 1-3 done (drivetrain, fork, shock, bars, wheel parts).
   `RestoreDesignedAttachments` re-hangs parts on their designed parents in levels saved before a part was added. Step 4: B7 brakes built as parts. Later: a drivetrain sim (chain tension, angle, wear -> skipping), not
   112 physics bodies.
