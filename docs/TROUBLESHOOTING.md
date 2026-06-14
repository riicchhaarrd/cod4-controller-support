# Troubleshooting

## No `[pad]` messages in the in-game console

Possible causes:

- The proxy DLL is not loaded.
- The original Miles DLL was not renamed to `mss32_real.dll`.
- Proton is loading a different DLL path.
- The executable layout was not resolved by the scanner.

Check the game folder layout:

```text
mss32.dll       proxy from this project
mss32_real.dll  original game Miles DLL
```

Under Proton, use:

```bash
WINEDLLOVERRIDES="mss32=n,b;SDL2=n,b;xinput1_4=n,b;xinput1_3=n,b;xinput9_1_0=n,b" %command%
```

## Game starts but audio is broken

The proxy forwards Miles exports to `mss32_real.dll`. Confirm the original DLL is next to the proxy and named exactly:

```text
mss32_real.dll
```

## Fire/ADS works but movement/look does not

This means the hook is loaded and button state is reaching `cmd->buttons`, but axes are not being read or movement/look is not being applied.

Open the console and look for:

```text
[pad] post src=... lx=... ly=... rx=... ry=...
```

Interpretation:

```text
lx/ly/rx/ry change while moving sticks
  The controller axes are visible. Check config and hook behavior.

Only lt/rt change, sticks stay 0.00
  Proton/Steam Input is exposing triggers but not sticks to SDL/XInput.

No samples appear
  The controller backend is not active, or diagnostics are not reaching Com_Printf.
```

Try Steam Input both enabled and disabled.

## Keyboard W/A/S/D movement stops working

This was a bug in an older build that synthesized gameplay W/A/S/D events and could clear real keyboard key state. Current builds do not synthesize gameplay W/A/S/D.

Update to the current source and confirm `controller_proxy.ini` has:

```ini
[move]
direct_cmd=1
```

## Right-stick left/right is inverted

Edit:

```ini
[look]
invert_x=0
```

If that makes it worse, set it back to `1`.

## Right-stick up/down is inverted

Edit:

```ini
[look]
invert_y=1
```

## Gyro does not work on DualSense

Gyro support is experimental. Sticks/triggers may work through XInput while gyro is unavailable because XInput does not expose motion sensors.

Check for console lines:

```text
[pad] gyro enabled via SDL
[pad] gyro unavailable: controller reports no sensor
[pad] gyro unavailable: SDL2.dll lacks controller sensor APIs
```

Things to test:

- Use a recent 32-bit Windows `SDL2.dll`.
- Try USB instead of Bluetooth.
- Try Steam Input enabled and disabled.
- Confirm `controller_proxy.ini` has `[gyro] enable=1`.

## Scanner does not find addresses

Run:

```bash
python3 tools/scan_iw3mp_hooks.py /path/to/iw3mp.exe
```

If key addresses are missing, that executable variant needs additional signatures or a manual profile. Do not force hard-coded addresses from another executable.
