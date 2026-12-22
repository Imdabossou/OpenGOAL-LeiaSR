# Glasses-free 3D (LeiaSR)

This fork adds real stereoscopic 3D to OpenGOAL, for LeiaSR displays such as the Samsung Odyssey 3D,
Acer SpatialLabs and ASUS Spatial Vision. The game is drawn once for each eye, so the depth is real
and not estimated from a 2D image. It is AI-assisted, unofficial, and not supported by the OpenGOAL
team: please don't report problems with it to them.

## Install it (Windows)

No game files are included: you need a disc image (`.iso`) made from your own copy of the game.

1. Unzip the package into its own new folder, not over an existing OpenGOAL install. The programs and
   the `data` folder belong together, because the 3D effect is partly in `data`.
2. Open a terminal in that folder and run `.\extractor.exe "C:\path\to\your-game.iso"`. This unpacks
   and builds the game, then starts it. It takes several minutes, and is only needed once.
3. After that, start the game with `.\gk.exe --game jak1 -- -boot -fakeiso` (or `jak2`, `jak3`).

## Use it

1. LeiaSR must be installed, and its own demo must work. Both kinds are supported:
   - the normal one, which came with the display or from its maker or Leia (1.34). The code was checked
     against 1.34.10. It has not been tried on many displays yet, and older versions may not work.
   - Leia's [developer preview](https://github.com/LeiaInc/LeiaSR-Runtime/releases), 1.39 or newer.
     Leia calls it a beta, and it replaces the installed LeiaSR, so only try it if the normal one
     doesn't work.
2. Start the game and put it in fullscreen or borderless mode on the 3D display, at its native
   resolution.
3. Press `Left Alt` to show the menu bar, then open `Settings` > `Stereoscopic 3D`.
4. Set `Mode` to `LeiaSR (glasses-free)`. The line below it says if it is running, or why not.
5. The first time, `3D Setup` opens. It takes a minute, and checks that each eye gets its own picture.
   Open it again with `Quick Setup`.

Each game has its own settings, so Jak 1, 2 and 3 can be set up differently. They are saved when the game
is closed.

### Depth

| Setting | What it does |
|---|---|
| Keep Steady | `World Scale` (default): the world always looks the same size, and the game adjusts the depth when the screen distance changes. `Depth`: the depth is fixed, and the size can seem to change. |
| World Scale | How big the world looks. Lower gives more depth, but looks more like a model. |
| Depth Limit | The depth never gets stronger than this. Lower it if distant things look double. |
| Depth | The strength of the effect, if the depth is kept steady |
| Presets | `Subtle`, `Normal` and `Strong` |

### Screen distance

| Setting | What it does |
|---|---|
| Automatic Screen Distance | Follows how close things are. It moves smoothly, and jumps when the camera cuts to another view. Off by default. |
| Pop-Out | For the automatic distance. `None`: almost everything is behind the screen, like looking through a window. `A Little`: the main character is about level with the screen. `More`: near things come out of it. |
| Screen Distance | Things at this distance are on the surface of the screen. Nearer things come out of it. |

### Picture and LeiaSR

| Setting | What it does |
|---|---|
| HUD Depth | Moves the HUD and menus in front of the screen (lower) or behind it (higher) |
| Hide Edges | Zooms in to hide the left and right edges, where things can be missing for one eye |
| Swap Eyes | For side-by-side and red/cyan, if the depth looks inside out |
| Head Tracking | Experimental. Move your head to look around things a bit, like through a window. It gets used to a new way of sitting in about 20 seconds. |
| Ghosting Reduction | For faint double images. `Automatic` leaves it to LeiaSR. Needs LeiaSR 1.39. |
| Reconnect LeiaSR | Try again after connecting the display or starting the runtime |
| Copy Report | Copies the details of the connection and your 3D settings, to paste in a bug report. `Runtime` says which LeiaSR is used. |

The other modes are `Side-by-Side` (half width, for other 3D displays) and `Red/Cyan Glasses`, which works
on any screen with cheap paper glasses.

### Shortcuts

| Key | Controller | What it does |
|---|---|---|
| `F6` | hold `R3`, d-pad left | Turn 3D on or off |
| `F7` | hold `R3`, d-pad down | Less depth |
| `F8` | hold `R3`, d-pad up | More depth |
| `F9` | hold `R3`, d-pad right | Save a 3D screenshot, with both eyes side by side at full size |

While `R3` is held, the game doesn't get the d-pad. Turn `Controller Shortcuts` off if that's in the way.
The message on the screen says where a screenshot was saved.

## Good to know

- Each frame is drawn twice, so it needs about twice the graphics power. Lower the game resolution or
  MSAA if the frame rate drops.
- Menus and subtitles are flat. `HUD Depth` moves them.
- The game leaves out things that are just outside its normal view. The scenery is extended for 3D, but the
  sky, water and characters can have a thin gap or appear late at the left and right edges. It's wider with
  more depth, and with head tracking. `Hide Edges` zooms in to cover the part that comes from the depth.
- Pre-rendered videos are flat.
- Jak 1 is the main target. Jak 2, Jak 3 and Jak X use the same code.

## How it works

See `game/graphics/opengl_renderer/stereo.h`. Vertex shaders that draw the scene call `stereo_scene` or
`stereo_screen`, which move each vertex sideways by an amount that depends on its depth. This is the
same as moving the camera with an off-axis projection. No game code (`goal_src`) is changed.
