# FudoSampleUnreal

A sample Unreal Engine 5.9 project that uses the Fudo plugin from [FudoEngine](https://github.com/munimaru62o/FudoEngine),
a real-time simulation engine for water, wind, heat and terrain.

> **Status: early development.** Editing the terrain, water flowing on it, and wind blowing around it work so far, and both reach Niagara particles. See FudoEngine for what is planned.

It is a project for developing and checking the plugin, not a game to ship.
It uses the plugin's debug module (FudoDebug), which is left out of shipping builds:
a Shipping build works without the debug views, which also checks that the plugin works without that module.

## Requirements

- Unreal Engine 5.9 and Visual Studio with the C++ game development workload
- Python 3.8+ and git
- Git LFS (assets such as `.uasset` and `.umap` are stored with it)

## Setup

The Fudo plugin is not committed to this repository.
`Tools/sync_deps.py` assembles it into `Plugins/Fudo/` from the FudoEngine commit pinned in `fudo-deps.lock.json`.
What goes where in the plugin is read from `Integrations/Unreal/plugin-layout.json` of that commit, the same file that FudoEngine packages its releases with.

```
python Tools/sync_deps.py
```

Then generate the project files from `FudoSample.uproject` and build, as for any C++ project.
To work on the plugin itself, link it to a FudoEngine working copy instead (see [Commands](#commands)).

## Trying it

Open `L_FudoNiagara` (the default level) and press Play.
The levels are in `Content/Maps/`, and each shows one part of Fudo:

| Level | What it shows |
|---|---|
| `L_FudoNiagara` (default) | A river and the wind, read by Niagara particles |
| `L_FudoSandbox` | Editing the terrain, and how the water and the wind change with it |
| `L_FudoTunnels` | Water under bridges, through a channel under a wall, and into a tunnel that you dig |
| `L_FudoCave` | A large cave made from a seed, with waterfalls from lake to lake: dig a way out for the wind and the water |
| `L_FudoWind` | The wind alone, drawn as arrows |
| `L_FudoWater` | A pool whose dam opens, with terrain built in code |
| `L_FudoCapture` | Water flowing along an ordinary level with a landscape |
| `L_FudoBuoyancy` | Things floating on the water, and carried away when a dam opens |

### Controls

In every level, the terrain can be edited and water added:

| Input | Action |
|---|---|
| WASD and mouse | Fly and look around |
| Left click | Dig the outlined cells, or fill them with stone |
| Right click | Switch between digging (yellow outline, centered on the cell you look at) and placing (cyan outline, on the face you look at) |
| 1, 2, 3 | Edit 1, 3 or 5 cells along each axis at once |
| F (hold) | Add water where you look, in a level with a water area (`AFudoWaterArea`) |

The sample's own drawing can be turned off from the console, e.g. to record the debug views alone:

| Console variable | What it does |
|---|---|
| `FudoSample.ShowEditOutline 0` | Hides the outline of the cells in view, and the mode on the screen (the cells are still edited) |
| `FudoSample.ShowWaterSurface 0` | Hides the water surface of `AFudoSampleWaterSurface`, and the one under bridges and in tunnels |

### L_FudoNiagara

Its walls, hill, rocks and river banks are ordinary static meshes, turned into terrain by an `AFudoCaptureArea`.

- In the south, a `UFudoWaterSourceComponent` makes a spring up the river, the river winds between rocks and under a bridge, and a `UFudoWaterDrainComponent` takes the water away at its foot.
  Leaves (`NS_FudoLeaves`) float down it, also under the bridge.
- In the north, the ambient wind of the `AFudoWindArea` blows from the west over a long wall, a hill, and a pocket open to the wind,
  and a `UFudoWindForceComponent` adds a gust near the ground upwind.
  White streaks (`NS_FudoWindTracers`) drift with the wind in the air, so the stalls behind the obstacles and the flow over them can be seen.
- The spring, the drain and the gust are empty actors with a component of the plugin, without any code.
- Both Niagara systems read the wind and the water through the plugin's `UFudoNiagaraParametersComponent`.

### L_FudoSandbox

A level to try editing in. All of its ground is Fudo terrain, shown as cubes, so every cell that is dug or placed can be seen.
The water and the wind show how they change:

- A pool on a plateau to break open.
- A river from a spring to a drain, with a bed that slopes down.
- A long wall, a hill and a pocket in the wind, with white streaks (`NS_FudoWindTracers`) drifting in it.

https://github.com/user-attachments/assets/827e7a6b-c5c7-4dd4-9b16-973c5b654dd5

*The side of the pool on the plateau is dug open, and the water runs down. Then stone is placed in its way, and the water is dammed.*

### L_FudoTunnels

Shows the water under the ground. Like in `L_FudoSandbox`, all of its ground is Fudo terrain, shown as cubes:

- **Bridges**: a river flows under a narrow and a wide bridge, and their decks stay dry.
- **Channel**: two pools with a high wall between them, joined by a channel under the wall.
  The west pool is filled when play begins. The water goes down through the channel and rises in the east pool, until both are about level.
- **Tunnel**: a hill next to a pool, with a tunnel from its east side that ends 2 m before the pool.
  Fly in and dig through the end: the pool runs out through the tunnel into the valley.

To see the water through the ground, enter `Fudo.Debug.ShowWater 1` in the console.

### L_FudoCave

A cave in a block of rock of 224 x 144 x 64 m, calculated from a seed when play begins. It is also a check that a large level runs well.
Five rooms with lakes, pillars and dripstones are joined by winding tunnels, each room lower than the one before.
A spring in the first room keeps the water running: it falls into one lake after the other, and slowly fills the last and deepest one.
The wind comes in at the entrance and leaves through a hole in the ceiling of the largest room.
Follow the water down to the last room, and dig through the wall at the end of the tunnel behind its lake, 4 m thick: then the wind blows through to there, too.

- An `AFudoSampleCave` fills the terrain and the lakes, and places the spring and the lights. Change its `Seed` for another cave (then also move the `PlayerStart` and the `NS_FudoWindTracers` actors to where its rooms are).
- An `AFudoSampleTerrainSurface` draws the terrain as a smooth surface with collision, and makes the changed parts again after an edit (Surface Nets, `FudoSampleSurfaceNets`).
- Fudo does not calculate water in the air, so an `AFudoSampleWaterfalls` lets soft pieces of water fall wherever water flows over an edge (`UFudoWater::FindWaterfalls`), also where you dig, with mist and drifting foam where they land.
  The surface of the water uses `MI_FudoSampleWaterNoDrops` here, which hides the steep plate that it has at a drop, and fades the water out smoothly before it.
- The main tunnels are 11 m wide, because a cell of the wind is 4 m. The wall to dig through is where no cell has both the air outside and the air in the cave, or the wind would pass through it before.

### L_FudoWind

The debug view draws the wind in each cell as an arrow.

### L_FudoWater

Its `AFudoSampleWaterSetup` builds the terrain, fills a pool, and opens the dam of the pool after 5 seconds.

### L_FudoCapture

Press Play and hold F to add water.
Its `AFudoCaptureArea` turns the landscape and the meshes in its box into terrain.
The terrain is baked by its `AFudoBakedTerrain` into `L_FudoCapture_FudoTerrain`, so the level is not captured when play begins.
After changing the level, press Bake on the `AFudoBakedTerrain` and save the level and the asset.

### L_FudoBuoyancy

Its pool, walls and rocks are ordinary static meshes, turned into terrain by an `AFudoCaptureArea` when play begins,
so the floating things collide with them while the water flows along the terrain.
An `AFudoSamplePool` fills the pool, and an `AFudoSampleDam` opens the gate of the dam after 5 seconds: it empties its terrain cells and removes its mesh.
Boxes and a log float with the plugin's `UFudoBuoyancyComponent`, each with its own `Buoyancy`:
one sinks, and the others float at different heights and are carried away when the dam opens.

### Shared by the levels

- Each level has an `AFudoSampleDebugViewSetup`, which chooses the debug views that are shown when play begins.
  For example, turn off `Show Terrain` on it in `L_FudoCapture` to see only the water on the landscape.
- The levels with water have an `AFudoSampleWaterSurface`, which draws the water as a surface with the material `M_FudoSampleWater`.
  It reads the water (level, depth and velocity of each column) through the plugin's `UFudoWaterParametersComponent` and `FudoWater.ush`: fast water turns white.
  Its `UFudoLowerWaterSurfaceComponent`, also of the plugin, draws the water under bridges and in tunnels with the same material.
  The look is not tuned yet.

## Commands

| Command | What it does |
|---|---|
| `python Tools/sync_deps.py` | Copy the commit in the lock file (the first run resolves `ref` in `fudo-deps.json` and writes the lock) |
| `python Tools/sync_deps.py --update` | Move the lock to the latest commit of `ref`, then copy |
| `python Tools/sync_deps.py --check` | Check that `Plugins/Fudo/` matches the lock (no network, exit 1 if not, including while it is linked) |
| `python Tools/sync_deps.py --local FudoEngine=../FudoEngine` | Copy from a local working copy of FudoEngine (the lock is not changed) |
| `python Tools/sync_deps.py --link FudoEngine=../FudoEngine` | Link `Plugins/Fudo/` to a local working copy with junctions (Windows) |
| `--yes` (added to any of the above) | Delete what the command replaces without asking |

To work on the plugin itself, use `--link`:
the files opened from this project are then the files of the FudoEngine working copy, and a change can be built right away.
Do not edit a copied `Plugins/Fudo/`: the next sync replaces it.

The script only deletes what it made itself: a `Plugins/Fudo/` copy with its `.fudo-sync.json`,
and the junctions and files that `--link` put into the FudoEngine working copy (recorded in `.deps/linked-files.json`).
If anything else is in their place, it stops with an error instead of deleting it.
Before deleting anything, it lists what it would delete and asks.
Answering anything but `y` leaves that dependency as it was and stops,
but dependencies that were already replaced earlier in the same run stay replaced.
When there is no answer to read (e.g. when run from another script without input), it stops unless `--yes` is given.
A junction is deleted by itself, never with the folder it points to.
Junctions and files that are already the same as what `--link` would make are kept, so running `--link` again asks nothing,
and several projects can link to the same working copy.

## License

[MIT](LICENSE), except for the files that carry an Epic Games copyright notice.
Those come from Unreal Engine's project template and are under the license named in them.
