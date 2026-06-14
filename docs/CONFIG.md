# Configuration

The proxy reads `controller_proxy.ini` from the same folder as `mss32.dll`.

## Default file

```ini
[look]
invert_x=1
invert_y=0
direct_view=1
mouse_delta=0

[gyro]
enable=1
ads_only=1
yaw_axis=1
pitch_axis=0
use_roll_for_yaw=0
invert_yaw=0
invert_pitch=0
yaw_scale=1.0
pitch_scale=1.0
deadzone=0.02
smoothing=0.15
ps5_hidapi_hints=1

[move]
direct_cmd=1

[general]
enable_gameplay=1
enable_menu_keys=1
```

## `[look]`

| Key | Default | Meaning |
|---|---:|---|
| `invert_x` | `1` | Flip right-stick yaw. Set to `0` if left/right is inverted. |
| `invert_y` | `0` | Flip right-stick pitch. |
| `direct_view` | `1` | Apply stick look directly to client view angles. |
| `mouse_delta` | `0` | Experimental path that injects into mouse-delta accumulation instead of direct view angles. |

## `[move]`

| Key | Default | Meaning |
|---|---:|---|
| `direct_cmd` | `1` | Add left-stick movement to `usercmd_s.forwardmove/rightmove`. |

Keyboard movement is preserved. Neutral left stick should not overwrite keyboard W/A/S/D movement.

## `[gyro]`

Gyro support is experimental and depends on SDL2, controller connection mode, Proton, and Steam Input behavior.

| Key | Default | Meaning |
|---|---:|---|
| `enable` | `1` | Enable SDL2 gyro path when sensor APIs are available. |
| `ads_only` | `1` | Apply gyro only while ADS/L2 is held. |
| `yaw_axis` | `1` | SDL gyro axis used for yaw. |
| `pitch_axis` | `0` | SDL gyro axis used for pitch. |
| `use_roll_for_yaw` | `0` | Use axis `2` for yaw instead of `yaw_axis`. |
| `invert_yaw` | `0` | Flip gyro yaw. |
| `invert_pitch` | `0` | Flip gyro pitch. |
| `yaw_scale` | `1.0` | Gyro yaw sensitivity multiplier. |
| `pitch_scale` | `1.0` | Gyro pitch sensitivity multiplier. |
| `deadzone` | `0.02` | Ignore small gyro drift in radians/sec. |
| `smoothing` | `0.15` | Low-pass smoothing factor. Range is clamped internally. |
| `ps5_hidapi_hints` | `1` | Set SDL PS5 HIDAPI hints before SDL init. |

## `[general]`

| Key | Default | Meaning |
|---|---:|---|
| `enable_gameplay` | `1` | Enable gameplay movement/look/button mapping. |
| `enable_menu_keys` | `1` | Enable menu navigation key synthesis. |

## Common changes

Right-stick left/right inverted:

```ini
[look]
invert_x=0
```

Disable gyro entirely:

```ini
[gyro]
enable=0
```

Always-on gyro:

```ini
[gyro]
ads_only=0
```

Disable menu key synthesis:

```ini
[general]
enable_menu_keys=0
```
