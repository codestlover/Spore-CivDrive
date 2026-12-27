
# CivDrive

Third-person control of your own vehicles in the **Civilization stage** of *Spore*. Take any of
your land vehicles, ships or aircraft and drive it yourself: the camera sits behind it, WASD drives, the mouse aims
and fires. Everything the vehicle does still goes through the game's own rules, ranges and cursors.

Current version: **1.0.18**. Download `CivDrive.sporemod` from the [Releases](../../releases) page.

## Controls

| Action | How |
| --- | --- |
| Take a vehicle | **Double-click** one of your vehicles on the planet or its icon in the vehicle list, or select it and **double-tap Shift** |
| Drive, sail, fly | **W / S** forward and back, **A / D** turn (the arrow keys work too) |
| Turn the camera | Hold the **mouse wheel** or the **right mouse button** and move the mouse. The cursor stays visible. Moving down lowers the camera behind the vehicle and turns it up to the sky (up to about 72°), so aircraft overhead can be seen and attacked from land and sea |
| Zoom | Mouse wheel |
| Aim | Hover a target: the game's own cursor appears (attack, spice claim or conversion, whichever the game would show) |
| Weapon range | A ring on the ground shows the vehicle's native weapon range. Green: the hovered target is in range; orange: drive closer. Aircraft targets get their ring at their own height |
| Attack with land and sea vehicles | **One left click** on the target. The vehicle opens fire once the target is within its native range |
| Attack with military aircraft (lasers) | **Hold the left button** to fire and release it to stop. While holding you can move the aim to another target |
| Religious vehicles (land, sea and air) | **One left click** selects a target and starts continuous faith attacks with the game's normal range and firing cycle. No holding or repeated clicks are needed. The attack continues after leaving manual control. Click another target to change it, or use a short right click to cancel. Living creatures, including land epics, are valid targets |
| Convert a city | With a religious vehicle, click a foreign city hall. Conversion can begin while buildings and turrets remain. The selection ring surrounds the city hall; its range color uses the game's actual conversion target at the city gate |
| Out of range | A click on a target out of range plays the game's refusal sound and gives no order |
| Stop the current attack | A short right click (without moving the mouse) |
| Claim a free spice source | The claim radius is read from the game's own claim behaviour (**24 m** from the source's centre) and drawn around the hovered source. Click inside it and the derrick starts at once; the vehicle stays where it is |
| Another nation's spice derrick | Military and religious vehicles attack or convert it from their native range. With an economic vehicle, drive inside the derrick's green ring, click it, then click **Bribe the Workers** in the native menu |
| Trade with or buy another nation's city | With an economic vehicle, click its **city hall**. The native menu offers only **Propose Trade Route / Trade With City** and **Buy City**, subject to the game's reachability, funds and trade progress rules. One click opens the menu for land, sea and air vehicles |
| Raid a tribe | Nothing to aim at: **drive into a tribe hut**. The game gets the raid order at that moment (let go of WASD on the hut and the game drives the last metres) |
| Capture a city | Destroy the city's buildings and turrets first (click them as usual). Then, with a military vehicle, hover the enemy city hall: the attack cursor appears. A click gives the game's own city attack order, the one the AI uses: the vehicle fires at the city hall from its native weapon range, and when the hall falls the city is captured, with the game's own cinematic. While buildings or turrets are left, a click on the city hall does nothing, as in normal play |
| Switch vehicles | **Double-click another of your vehicles** on the planet or in the list: the camera flies over and the control moves to it. A click on your own vehicle is never an attack |
| Name of a planet in the sky | Hover a planet or moon in the sky: its name appears in the game's own tooltip. The whole visible disc of the planet answers |
| Number keys | Do nothing while you drive, so a stray key does not jump the camera away. They work as usual again in the strategic view |
| Back to the strategic view | **Double-tap Shift**. The view flies back to the strategic camera, which stays where it was |
| Game menu | **Esc** ends the control at once (the strategic camera jumps over the vehicle) and opens the game's menu |

On the **minimap** the game's green camera arrow stays where it is, and the vehicle you drive is marked with a
smaller **yellow copy** of it (the game's own icon, recoloured), pointing where the vehicle heads.

## What it does

- **Bones, rocks and vehicles.** Ground vehicles and ships collide with the meshes of large rock formations, and with
  the rocks and bones scattered across the planet at the game's own obstacle radius for each of them. The driven
  vehicle and every other unit collide by their real, turned bodies, so they stop where they touch and an aircraft
  passes over ground units. If a vehicle is already inside an obstacle, it can move back out.
- **Collisions have consequences.** Each touch gives both vehicles minor native collision damage, with the game's own
  sparks of anti-tank fire and the grinding of a broken-down vehicle for as long as the bodies rub. The crew of the
  driven vehicle calls "taking fire" over the radio. An AI-driven vehicle that was hit backs off to a safe distance
  with a native move order, unless its empire is at war with you, dislikes you or is already attacking you. Your own
  vehicles keep the order they are carrying out; only idle ones make way. An AI vehicle driving into yours stops at
  the contact or slides along its side. A single bump counts for no one, and neither does following a vehicle that
  drives away from you; ramming the same vehicle again and again, or keeping it pinned for about five seconds, is an
  attack by your empire, with the game's diplomatic consequences.

- **Entering and leaving** is a smooth camera flight of about a second with a custom pixel shader
  (`shaders/transition_ps.hlsl`): a radial zoom blur, chromatic aberration, speed lines, a flash and a vignette. A
  faint vignette stays while you drive. The game's own d3dx9 compiles the shader the first time you enter.
- **Attacks are native.** Clicks issue the game's own orders, so attacks on vehicles, cities and turrets, spice
  claims, conversion and trade follow the game's rules. **The ranges are native too**: the weapon's own range check,
  the spice source's own claim radius, and the raid on arrival at the hut, as the game does it.
- **You choose the targets.** While you drive, the vehicle does not acquire nearby enemies or retaliate without
  your command. Religious vehicles keep attacking the target chosen with one click, including after returning to
  the strategic view. Military aircraft fire only while the button is held. A short right click cancels the order.
- **Economic vehicles can trade and buy targets while you drive.** Click a foreign spice derrick to bribe its
  workers, or a foreign city hall for a menu with trade and purchase actions. The menu buttons work during piloting;
  clicking a menu never also attacks the object behind it. For economic vehicles, only spice targets change the
  range ring's color. A foreign derrick's ring is green inside and orange outside, using the same radius for drawing
  and checking range. Opening its bribe menu and issuing the bribe order both require being inside the green zone;
  driving away after opening the menu does not bypass that check. Cities, buildings and vehicles keep white rings
  because economic vehicles cannot attack. City trade and purchase still use the game's native conditions.
  Once you select an action, release WASD to let the vehicle complete its native order. After a city accepts a trade
  proposal, the vehicle automatically starts deliveries; choosing **Trade With City** a second time is not required. Pressing **WASD or any arrow key** cancels that
  vehicle's trade/proposal order and returns manual control immediately. Releasing the key does not resume
  deliveries; select **Trade With City** again when you want to restart them. The trade agreement stays in place.
- **Movement rules.** Land vehicles do not drive into cities (the walls and the gates and dock that stick out of
  them). Ships stay in the water. Aircraft fly at the game's own cruising height and start to climb before high ground
  reaches them. The top speed is the vehicle's native speed, on the flat and downhill alike.
- **Weight and inertia.** Every kind of vehicle handles in its own way, scaled to its native speed and its size. The
  throttle builds up, letting go of **W** coasts, and **S** brakes much harder before it reverses. Steering builds up
  and fades instead of snapping, and a fast vehicle needs more room to turn. Ships and aircraft keep sliding for a
  moment after the bow has turned. Hills slow land vehicles down but never stop them. Hovering land vehicles glide,
  aircraft bank into turns and raise the nose to climb, helicopters dip it to accelerate, and aircraft that the game
  itself never banks stay level.
- **Obstacles take only the speed that goes into them.** At walls, shores, rocks and other vehicles the vehicle stops
  at the contact and slides along with the speed that is left. While you hold **W** or **S** without steering, the
  vehicle turns along the obstacle, unless you drive into it head-on. Clipping a vehicle or a rock with a corner costs
  speed and lets you past. Turning beside another vehicle or a scattered rock pushes the hull off it instead of
  through it.
- **Land vehicles can drive into water.** They drive on along the sea floor, and the deeper the hull sinks, the
  slower they go and the harder and more often the water damages them (native drowning damage), from about 1% of
  their health per second at the wheels to about a quarter per second fully under. They can drive back out if they
  make it in time. The crew reports the danger over the radio.
- **It drives on the ground**: the vehicle tilts with the slope and rides on a suspension: the nose rises on the
  throttle, dips on the brakes and after a hit, and the body leans out of turns. Hovering vehicles do the opposite:
  they dip the nose to speed up and lean into turns. Over a sharp crest or a cliff edge a vehicle leaves the ground,
  falls and lands on its suspension. Ships rock on the swell.
- **Sound, animation and shadows as in normal play.** The game gets the vehicle's real velocity, so wheels and
  tracks turn, the engine sounds and dust, wakes and contrails appear. Wheels, legs and tentacles follow the driven
  speed, turn when the vehicle turns on the spot and hold their pose when it stops, instead of snapping back to the
  first frame; they continue from there when it moves again. The audio listeners follow the camera and the vehicle,
  so engines, weapons and city alarms nearby are heard. Shadows are computed around the vehicle, even when the
  strategic camera is far away.
- **The driven vehicle is marked in the vehicle list.** Its selection frame in the game's vehicle list glows red
  instead of the native yellow while you drive it, and turns yellow again when you leave it.
- While you drive, the game does not move the vehicle itself (even the attack AI cannot drag it away), and after you
  leave it stays where you left it. A vehicle taken over on the move keeps rolling. After the game has driven it for an
  order (trade, a raid, a spice claim), you carry on from the heading and the height it has at that moment, and with a
  movement key down also from its speed. The city pop-up is hidden, except over a city hall, where it shows the city's
  information as in normal play.
- **Cinematics and the city editor keep working.** When the game plays a cinematic (a city capture, for example),
  opens the city editor or switches to another camera, it gets the camera, the sound and the controls back for that
  time, and the vehicle waits. Afterwards the view flies back behind the vehicle and you carry on driving.
- Pausing the game stops your vehicle too. Minimising the game does not end the control.

## Installation

1. Install the [Spore ModAPI Launcher Kit](https://davoonline.com/sporemodder/rob55rod/ModAPI/Public/index.html)
   if you do not have it yet.
2. Open `CivDrive.sporemod` with **Spore ModAPI Easy Installer**, or copy `CivDrive.dll` into
   `Spore ModAPI Launcher Kit/mLibs/` by hand.
3. Start the game with **Spore ModAPI Launcher**. If the game was already running, restart it completely.

To remove the mod, use **Spore ModAPI Easy Uninstaller → CivDrive**, or delete `mLibs/CivDrive.dll`.

## Compatibility

CivDrive supports version 3.1.0.29 (October 2024) of *Spore Galactic Adventures*, whichever store it comes from:

- **GOG**: the `SporeApp.exe` of the current GOG download. It is the same file as the `SporeApp_ModAPIFix.exe` below
  (SHA-256 `dc04aee5a3debc3f1ad4c1a937460e99a29b9bd3bc285008be83615dd5e59a37`), so everything checked with one holds
  for the other.
- **EA app and Origin**: `SporeApp_ModAPIFix.exe`, which the ModAPI Launcher Kit runs in place of the game's own
  executable.
- **Steam**: `SporeApp.exe`, the same game build with a section of Steam's protection on top.

The older version 3.1.0.22 (March 2017) from GOG or Steam and the disc version have not been checked and may leave the
mod switched off: update the game first. **Spore ModAPI Easy Uninstaller** shows the version of your copy in its
bottom left corner.

The mod creates no files at all: no settings and no log. On start it checks the game's code byte for byte. If the code
is different, or another mod changed the same places in an unexpected way, CivDrive changes nothing and a double click
on a vehicle simply does nothing.

It works on Windows as well as under Wine and Proton, with GOG, Steam and EA app copies alike. On Windows, address
space layout randomization (ASLR) can load the game away from its usual address, and the loader then adjusts every
address stored in the game's code to match. CivDrive reaches every game function and value through the address the
game was actually loaded at, and its byte checks take the loader's adjustments back out, so they compare the same
code wherever the game sits. Up to 1.0.14 those checks failed on Windows and the mod did nothing there.

Mods that hook the same game functions work alongside it, in any load order. For example,
[Civ Challenge](https://github.com/codestlover/Spore-CivChallenge) also hooks vehicle orders and the start of a spice
derrick: CivDrive puts its hook in front of the other mod's, the other mod does the same, and both run. Orders that
you give through the game's interface (the city capture button) are recognised even when another mod's hook sits in
front of CivDrive's. Mods that replace the game's own functions of a vehicle in its function table are accepted as
well ([Beatuy!SpaceStage](https://github.com/codestlover/Spore-BeatuySpaceStage), for example, replaces the vehicle's
damage, weapon range and target functions): CivDrive calls through them, so collision and water damage, native ranges
and the target rules keep working next to them. When another mod refuses a raid (Civ Challenge's *No land raids*
rule), driving into a hut plays one refusal, and CivDrive does not try that hut again until the vehicle has driven
away.

## Building from source (Linux)

> **A note from the author:** I build and test this mod only on Linux. I personally have no idea how to build it on
> Windows, so there are no Windows build instructions here and I cannot help with a Windows build.
> To play the mod, you don't need to build anything: just use the `.sporemod` from Releases.

The mod is a 32-bit Windows DLL cross-compiled with clang-cl. Tested with:

- LLVM 21.1.8: `clang-cl`, `lld-link`, `llvm-lib`, `llvm-mt` and `llvm-rc` in `PATH` (on Debian and Ubuntu the last
  three come with the `llvm` package)
- CMake 4.3.4 (3.20 or newer is required) and `make`
- GNU `bash` 4.4 or newer, coreutils, findutils and grep (with `-P`), plus `git`, `curl`, `unzip` and `tar`
- clang-format 21, only for `cmake/format.sh`

Like every file of the project, each script starts with an empty line (see
[Formatting and the layout guard](#formatting-and-the-layout-guard)), so the scripts have no shebang line and are run
with `bash`.

### Build

```sh
git clone https://github.com/codestlover/Spore-CivDrive.git && cd Spore-CivDrive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-clangcl-i686.cmake \
    -DCIV_ACCEPT_MSVC_LICENSE=ON
cmake --build build
```

This produces `build/bin/CivDrive.dll`. The build is reproducible: with CMake 3.27 or newer and the pinned
dependencies it gives byte-identical binaries in any folder, so a build can be compared with the `CivDrive.dll`
inside the release `.sporemod`.

The transition shader is embedded into the DLL as text at build time and compiled by the game's own d3dx9 at run
time, so building needs no shader compiler.

### Dependencies

The first `cmake` run downloads everything the build needs into `deps/`, which git ignores, by running
`cmake/setup.sh`:

- `deps/Spore-ModAPI`: the [Spore ModAPI SDK](https://github.com/Spore-Community/Spore-ModAPI) at tag `v2.5.559`,
  checked by commit hash.
- `deps/sdk`: its headers with a few small fixes so that clang-cl accepts them.
- `deps/Detours`: [Microsoft Detours](https://github.com/microsoft/Detours) at tag `v4.0.1`, checked by commit hash.
- `deps/modapi`: `SporeModAPI.lib` from the `v2.5.559` release, checked by SHA-256.
- `deps/msvc-sdk`: the MSVC CRT 14.44 and Windows SDK 10.0.26100 for x86, downloaded with
  [xwin](https://github.com/Jake-Shadle/xwin) 0.10.0. If `xwin` 0.10.0 is not in `PATH`, the script downloads that
  release into `deps/.xwin` and checks it by SHA-256 (x86_64 and aarch64 Linux).

The MSVC CRT and Windows SDK come under the Microsoft license and are not redistributed.
`-DCIV_ACCEPT_MSVC_LICENSE=ON` means you accept that license; without it the first `cmake` run stops and explains
the choice. If you already have an xwin "splat" tree, pass `-DCIV_MSVC_SDK=/path/to/tree` instead (keep it outside
the repository). To keep the dependencies outside the repository, pass `-DCIV_DEPS=/some/dir` or set `CIV_DEPS` in
the environment before the first `cmake` run: an absolute path to a folder used only for these dependencies. The
same folder can be shared with [Civ Challenge](https://github.com/codestlover/Spore-CivChallenge), which prepares
the same dependencies with the same script. To change `CIV_DEPS` or `CIV_MSVC_SDK` later, configure a new build
folder. `deps/` needs about 1 GB; xwin's download cache is removed once the SDK is unpacked.

Later runs reuse `deps/`. `setup.sh` records its own checksum in `deps/.setup-stamp`, so when a new version of the
script arrives (for example after `git pull`), the next `cmake` run prepares the dependencies again. The script can
also be run by hand: `bash cmake/setup.sh --accept-msvc-license`. It also accepts `--xwin PATH`, `--xwin-cache PATH`
and `--msvc-sdk PATH`, and reads `CIV_DEPS` from the environment.

### Testing and releases

Releases are checked with an offline replica of the mod's own code checks against the game executable, the same checks
against the EA/Origin executable, which is also GOG's, and the Steam one, mapped at other base addresses with the
loader's relocations applied, a Wine test of the relocation reader on those images, tests of the vector maths and of
the whole driving code over artificial terrain, and a Wine test that the game's caller of an order is found through
another mod's hook in front of CivDrive's. These tools and the packaging scripts work on the game's own code, which
cannot be redistributed, so they are not part of this repository, and the `.sporemod` is only published on the
[Releases](../../releases) page.

## Project layout

| Path | Contents |
| --- | --- |
| `src/core` | Entry point and hooks, the fixed tuning values |
| `src/game` | Access to the game: functions through the ModAPI SDK's address table and raw addresses, each checked byte for byte at whatever address the game is loaded; the caller detection |
| `src/pilot` | The control mode: input, driving, camera, attacks, spice claims, raids, the minimap marker; `Motion.hpp` holds the driving physics without any calls into the game |
| `src/render` | The transition layer with its shader, the range rings and the minimap marker |
| `src/math` | Vector maths |
| `shaders` | The transition pixel shader |
| `cmake` | The clang-cl cross toolchain and the scripts `setup.sh`, `layout.sh`, `format.sh` |

### Formatting and the layout guard

```sh
bash cmake/format.sh
```

This formats the C++ sources with clang-format 21 and fixes the framing of the files. To use a specific clang-format
binary, set `CLANG_FORMAT=/path/to/clang-format`.

The build also enforces the project layout with `cmake/layout.sh`. It checks every file of the project tree except
the build and dependency folders and editor and tool caches:

- Every text file starts with exactly one empty line and ends with exactly two.
- C++ headers use `.hpp`.
- `src/` keeps its files in subdirectories.

CMake runs this check at configure time and before every build. Any violation stops the build with a list of files.
`bash cmake/layout.sh --fix` fixes the framing. The first rule is also why the scripts have no shebang: `#!` only
works on the very first line of a file.

## Credits and license

CivDrive is licensed under **GPL-3.0-or-later** (see [`LICENSE`](LICENSE)).

- [Spore ModAPI SDK](https://github.com/Spore-Community/Spore-ModAPI) by Eric Mor and contributors, GPL-3.0-or-later.
- [Microsoft Detours](https://github.com/microsoft/Detours), MIT, fetched by `cmake/setup.sh`.
- The build scripts in `cmake/` come from [Civ Challenge](https://github.com/codestlover/Spore-CivChallenge).

Full notices are in [`NOTICE.md`](NOTICE.md) and [`licenses/`](licenses). Spore and Galactic Adventures belong to
Electronic Arts/Maxis. This repository and the release contain no game executables, game assets, save data or
decompiled game code. The minimap marker is cut at run time from the game's own icon atlas; no game image is
included.

