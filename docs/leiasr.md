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
4. Set `Mode` to `LeiaSR (glasses-free)`. The line below the sliders says if it is running, or why not.

| Setting | What it does |
|---|---|
| Mode | `Off`, `LeiaSR`, or `Side-by-Side` (half width, for other 3D displays and for testing) |
| Depth | The strength of the effect. Lower it if distant things look double. |
| Depth presets | `Subtle`, `Normal` and `Strong` set the depth to 0.01, 0.02 or 0.04. |
| Automatic Screen Distance | Follows how close things are, so that near ones don't come out of the screen too far. Off by default. |
| Screen Distance | Things at this distance are on the surface of the screen. Nearer things come out of it. |
| Keep Proportions | On: shapes are right, but a thin strip at the top and bottom of the view is cut off, more with a higher Depth. Off: the full height is visible, but the view is stretched sideways a little. |
| Reset 3D Settings | Puts everything above back to its default, except the mode |
| Reconnect LeiaSR | Try again after connecting the display or starting the runtime |
| Copy Report | Copies the details of the connection to the display, to paste in a bug report. `Runtime` says which LeiaSR is used. |

These keys work without opening the menu:

| Key | What it does |
|---|---|
| `F6` | Turn 3D on or off |
| `F7` | Less depth |
| `F8` | More depth |

The settings are saved when the game is closed.

## Good to know

- Each frame is drawn twice, so it needs about twice the graphics power. Lower the game resolution or
  MSAA if the frame rate drops.
- Menus and subtitles stay flat, on the surface of the screen.
- Pre-rendered videos are flat.
- Jak 1 is the main target. Jak 2, Jak 3 and Jak X use the same code.

## How it works

See `game/graphics/opengl_renderer/stereo.h`. Vertex shaders that draw the scene call `stereo_scene` or
`stereo_screen`, which move each vertex sideways by an amount that depends on its depth. This is the
same as moving the camera with an off-axis projection. No game code (`goal_src`) is changed.
