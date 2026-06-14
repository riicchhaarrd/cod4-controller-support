# Default controls

The proxy maps controller input to existing multiplayer command state and key events.

## Gameplay

| Controller input | Action |
|---|---|
| Left stick | Move forward/back/strafe through `usercmd_s.forwardmove/rightmove` |
| Right stick | Look through client view angles |
| Right trigger / R2 | Fire |
| Left trigger / L2 | ADS |
| Left shoulder / L1 | Sprint candidate |
| B / Circle | Crouch candidate |
| Left stick press / L3 | Prone candidate |
| A / Cross | Jump key event |
| X / Square | Reload key event |
| Y / Triangle | Mouse-wheel-down key event, usually weapon switch |
| Back / Select | Tab key event, usually scoreboard |
| Start / Options | Escape key event |

Button-bit labels marked as candidates should be tested with the specific game version and binds.

## Menus

Menu mode is detected through the engine keycatcher state.

| Controller input | UI key event |
|---|---|
| A / Cross | Enter |
| B / Circle | Escape |
| Start / Options | Escape |
| D-pad | Arrow keys |
| Left stick | Repeating arrow keys when moved past threshold |

Gameplay W/A/S/D key synthesis is intentionally not used because synthetic key-up events can interfere with real keyboard movement.
