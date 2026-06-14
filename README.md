# CoD4 MP Controller Support

A Windows 32-bit `mss32.dll` proxy that adds controller support to Call of Duty 4: Modern Warfare multiplayer (`iw3mp.exe`) executables.

The project is intended to be built on Linux with MinGW-w64 and can run under Windows or Steam Proton. It does not include any game files, Miles Sound System binaries, SDL2 binaries, or copyrighted assets.

## Status

Implemented:

- SDL2 GameController input.
- XInput fallback for Proton/Steam Input.
- Left-stick movement through the MP `usercmd_s` movement bytes.
- Right-stick look through the client view-angle path.
- Trigger/button mapping for fire, ADS, sprint, crouch, prone, jump, reload, weapon switch, and scoreboard.
- Basic menu navigation through synthesized UI key events.
- Runtime signature scanning executable layout.
- In-game diagnostics through `Com_Printf` with `[pad]` prefix.
- Experimental SDL2 gyro support for DualSense-class controllers.

Not implemented:

- Target-aware aim assist, slowdown, auto-aim, or target selection.
- Anti-cheat bypasses.
- Single-player support.
- Bundled SDL2 or game binaries.

## Quick build

Install a 32-bit Windows MinGW-w64 compiler.

Debian/Ubuntu:

```bash
sudo apt install g++-mingw-w64-i686 make
make clean
make
```

Arch:

```bash
sudo pacman -S mingw-w64-gcc make
make clean
make CROSS=i686-w64-mingw32-
```

Output:

```text
build/mss32.dll
```

Native Linux `g++` cannot build this project because the output must be a PE32 Windows DLL and the source uses Win32 APIs such as `windows.h`.

## Quick install

In the game folder:

```text
iw3mp.exe
mss32.dll              proxy built by this project
mss32_real.dll         original game mss32.dll renamed
SDL2.dll               32-bit Windows SDL2 runtime, optional but recommended
controller_proxy.ini   copied from this repository
gamecontrollerdb.txt   optional SDL controller mapping database
```

Steps:

```text
1. Rename the original game mss32.dll to mss32_real.dll.
2. Copy build/mss32.dll into the game folder as mss32.dll.
3. Copy controller_proxy.ini into the game folder.
4. Copy a 32-bit Windows SDL2.dll into the game folder when using SDL input.
```

## Configuration

Runtime settings are read from:

```text
<game>/controller_proxy.ini
```

Common settings:

```ini
[look]
invert_x=1
invert_y=0

[gyro]
enable=1
ads_only=1

[general]
enable_gameplay=1
enable_menu_keys=1
```

Full documentation: [docs/CONFIG.md](docs/CONFIG.md).

## Diagnostics

Open the in-game console and look for lines prefixed with:

```text
[pad]
```

Examples:

```text
[pad] controller proxy v14-github-ready active: SDL=1 gyro=0 XInput=1
[pad] post src=xinput lx=0.00 ly=-0.80 rx=0.35 ry=0.00 lt=0.00 rt=0.00 gyro=0 ...
```

If triggers work but sticks do not, check whether `lx/ly/rx/ry` change in the console diagnostics. Troubleshooting details are in [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md).

## Known executable profile

Run the scanner on your local executable:

```bash
python3 tools/scan_iw3mp_hooks.py /path/to/iw3mp.exe
```