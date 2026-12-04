# DS (korys kool konsoles)

This branch is [melonDS](https://github.com/melonDS-emu/melonDS) 1.1, changed to be the emulator inside **DS**, one
app of a small family of Mac apps that all look and work the same (one per console; only the colours and the console's
name differ).

What is changed here:
- `src/frontend/qt_sdl/korys/`: the family's home screen (drop a game on the window, games played recently with their
  own icons, a short launch animation) and a play log of frame rates, so settings can be tuned from real use;
- the window shows that home screen whenever no game runs; it is called "DS" everywhere;
- settings live in `~/Library/Application Support/DS`; defaults are set for Apple M-series Macs (OpenGL 3D at 3×,
  JIT on);
- `.github/workflows/ds-mac.yml` builds it for Apple-chip Macs (-mcpu=apple-m2, LTO).

No games, BIOS or firmware are in this repository. melonDS is GPL-3.0; so are these changes.
