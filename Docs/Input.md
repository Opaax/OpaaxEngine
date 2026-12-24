# Input

What the player presses, from the device to the game. Gameplay names actions, never keys: an action
(`InputActionAsset`) is what the game reads, a mapping context (`InputMappingContextAsset`) binds keys,
mouse buttons and gamepad buttons to it. Their files are in [AssetFormats.md](AssetFormats.md#input-inputactionasset-inputmappingcontextasset),
the player's own keys in [Settings.md](Settings.md#the-keys).

## One action, several devices

A context lists as many mappings as you want for one action, so a jump on the keyboard and on the
gamepad is two of them:

```json
{ "Action": "Input/Jump.opaaxasset", "Key": "Space", "Modifiers": [], "bConsume": true },
{ "Action": "Input/Jump.opaaxasset", "Key": "Gamepad_FaceButton_Bottom", "Modifiers": [], "bConsume": true },
{ "Action": "Input/Move.opaaxasset", "Key": "Gamepad_Left2D", "Modifiers": [], "bConsume": true }
```

The values of an action's mappings are added. An action read as a direction takes `Normalize`, so two
devices at once do not go faster.

## The gamepad's codes

A face button is named by its place, not by its letter: the bottom one is A on an Xbox gamepad, Cross on
a PlayStation one and B on a Switch one.

| Code | Is |
|---|---|
| `Gamepad_FaceButton_Bottom`, `_Right`, `_Left`, `_Top` | The four buttons on the right |
| `Gamepad_DPad_Up`, `_Down`, `_Left`, `_Right` | The directional pad |
| `Gamepad_LeftShoulder`, `Gamepad_RightShoulder` | The buttons above the triggers |
| `Gamepad_LeftTrigger`, `Gamepad_RightTrigger` | A trigger as a button |
| `Gamepad_LeftTriggerAxis`, `Gamepad_RightTriggerAxis` | How far it is pulled, 0 to 1 (`Axis1D`) |
| `Gamepad_Left2D`, `Gamepad_Right2D` | A whole stick (`Axis2D`): one mapping, no modifier |
| `Gamepad_LeftX`, `Gamepad_LeftY`, `Gamepad_RightX`, `Gamepad_RightY` | One axis of a stick, -1 to 1, up and right positive |
| `Gamepad_LeftStick_Up`, `_Down`, `_Left`, `_Right` (and `Gamepad_RightStick_...`) | A stick's direction as a button |
| `Gamepad_LeftStick`, `Gamepad_RightStick` | A stick pressed down |
| `Gamepad_Special_Left`, `Gamepad_Special_Right` | View and Menu, Share and Options, - and + |

Several codes read one stick or one trigger. A mapping that consumes one of them consumes the others: a
menu on `Gamepad_LeftStick_Up` leaves nothing to a `Gamepad_Left2D` in the context below it.

## Several gamepads

Up to four are read, and all of them drive the one player: a button is down while any gamepad holds it, a
stick or a trigger reads the one moved the most. Unplugged, a gamepad releases what it held. While the
window does not have the focus nothing is read, and a button held when it comes back is not a press.

In the editor, a gamepad reaches the game under the same conditions as the keyboard: playing, not paused,
the viewport hovered or focused. The Input panel shows the gamepads connected, the sticks and the
triggers, and the buttons down.

## Dead zones: `Input.config`

| Value | Default | Does |
|---|---|---|
| `Gamepad.StickDeadZone` | `0.2` | A stick moved less than this reads 0. The zone is round: it is the stick's, not each axis's |
| `Gamepad.StickFullAt` | `0.95` | A stick moved this far reads 1: many do not reach their edge |
| `Gamepad.TriggerDeadZone` | `0.05` | A trigger pulled less than this reads 0 |
| `Gamepad.PressAt` | `0.5` | A trigger, or a stick's direction, as a button: pressed from here (dead zone applied) |
| `Gamepad.ReleaseAt` | `0.4` | Released below here, so it does not flicker around `PressAt` |

Edited in the Config panel, they apply at once. A `DeadZone` modifier on a mapping comes on top.

## Testing

A script needs no gamepad: `input.gamepad` plugs one in, `input.key` presses its buttons, `input.stick` and
`input.trigger` hold a value until they are moved again ([Automation.md](Automation.md#commands)).
`TestWorld/Tests/Gamepad.json` plays with one. While a script has the input, the real gamepads are not
heard.

## How it is built

- `GlfwGamepads` (`Platform/Glfw`) reads the gamepads after the window's events and compares each with
  its last state (`SendGamepadChanges`). What changed goes through the window's callback as events
  (`InputEvents.h`, category `Gamepad`), so the editor's routing and a script's ownership of the input
  apply to them. An axis is sent at every poll while it is moved, so a reset does not lose it.
- `InputManager` merges the gamepads and applies `GamepadSettings`. Its state has one place per code
  (`KeyIndex`, `KeyFromIndex`): use them, never a code as an index.
- `InputActionEvaluator` reads `GetKeyValue2D`, and `ConsumeKey` marks a key with every code of its stick
  or trigger.
- The type of a gamepad (`EGamepadType`) comes from the maker's USB id. Through Steam Input or an XInput
  adapter, every gamepad says it is an Xbox one.

## Not there yet

Telling which device the player uses, menus moved through with a gamepad, a controls menu that keeps the
keyboard's and the gamepad's keys apart, button names and icons in texts, rumble, one gamepad per player.
