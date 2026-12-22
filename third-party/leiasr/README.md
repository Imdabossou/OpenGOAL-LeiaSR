# LeiaSR SDK loader

Unmodified headers and static loader from Leia's official LeiaSR SDK 1.39.2
(https://github.com/LeiaInc/LeiaSR-Runtime/releases/tag/v1.39.2), see LICENSE.txt.

Only the loader is linked. It finds the LeiaSR runtime at run time, so the game still starts on
computers that do not have it.

The loader only finds runtimes which have `LeiaSR_runtime.dll`. Older LeiaSR installs are used without
the SDK, see `game/graphics/opengl_renderer/leiasr_legacy.cpp`. The SDK's own fallback for those
(`srSDK_runtime_static.lib`) is not used, because it needs functions that LeiaSR 1.34 doesn't have.
