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

One gamepad is read by default, `Gamepad.MaxGamepads` in `Input.config`: another one plugged in waits until the
first is unplugged. Up to four can be read, and all of them drive the one player: a button is down while any
gamepad holds it, a stick or a trigger reads the one moved the most. At 0 or less gamepads are not read. Unplugged, a gamepad releases what it held. While the
window does not have the focus nothing is read, and a button held when it comes back is not a press.

In the editor, a gamepad reaches the game under the same conditions as the keyboard: playing, not paused,
the viewport hovered or focused. The Input panel shows the gamepads connected, the sticks and the
triggers, and the buttons down.

## Which device the player uses

`InputDeviceSubsystem` (a game instance subsystem) says it: `GetDevice()` (`KeyboardMouse` or `Gamepad`) and
`GetGamepadType()` (`Generic`, `Xbox`, `PlayStation`, `Switch`). It publishes on the event bus, before the UI
and the actions read the frame:

| Event | When |
|---|---|
| `InputDeviceChanged` (`Device`, `GamepadType`) | The player went to the other device, or to a gamepad of another type: change the prompts and the icons |
| `GamepadConnected` (`Pad`, `Type`) | One was plugged in; one already there when the game starts sends it on the first frame |
| `GamepadDisconnected` (`Pad`, `bWasInUse`) | One was unplugged; `bWasInUse`: the player was on it and none is left, so a game pauses |

```cpp
GetContext().Events.GetEventBus().Subscribe<Opaax::InputDeviceChanged>(this, &Prompts::HandleDeviceChanged);
```

The device is the one used last. A key, a click, the wheel and a gamepad's button switch at once. The mouse
switches after a real move, and a stick or a trigger when it leaves rest, so a bumped table or a stick held
while the mouse moves does not make the icons blink. Plugging a gamepad in is not using it; unplugging the
last one goes back to the keyboard.

While a gamepad is used the cursor is hidden, menus included ([Customizing.md](Customizing.md#the-mouse-cursor)).
A click in a menu whose cursor is hidden only brings it back: neither the UI nor the game gets it.

## In the editor

The window of a mapping context shows one block per action, its keyboard and mouse keys then its gamepad's.
The **+** beside a device adds a key to the action:

- **Listen...** waits for the key or the button you press (Escape, or the gamepad's View, cancels);
- **WASD**, **Arrows** and **D-pad** add four mappings that make a direction, **Left stick** and **Right
  stick** one that does;
- the list below has every key of the device.

**Up** and **Down** move the selected mapping among its action's on that device, the order a controls menu lists
them in. The file stays a plain list.

## Settings: `Input.config`

| Value | Default | Does |
|---|---|---|
| `Gamepad.MaxGamepads` | `1` | How many gamepads are read at once, up to 4; 0 or less: none |
| `Gamepad.StickDeadZone` | `0.2` | A stick moved less than this reads 0. The zone is round: it is the stick's, not each axis's |
| `Gamepad.StickFullAt` | `0.95` | A stick moved this far reads 1: many do not reach their edge |
| `Gamepad.TriggerDeadZone` | `0.05` | A trigger pulled less than this reads 0 |
| `Gamepad.PressAt` | `0.5` | A trigger, or a stick's direction, as a button: pressed from here (dead zone applied) |
| `Gamepad.ReleaseAt` | `0.4` | Released below here, so it does not flicker around `PressAt` |
| `Device.MouseTravel` | `10` | Pixels the mouse goes, without stopping, before the player is seen as using it |
| `Device.StickTravel` | `0.25` | How far a stick or a trigger goes, past its dead zone, before the player is seen as using the gamepad |
| `Navigation.Context` | `/Engine/Input/UINavigation.opaaxasset` | The keys that move in menus: a mapping context with the actions `UI.Up`, `UI.Down`, `UI.Left`, `UI.Right`, `UI.Accept`, `UI.Back` ([UI.md](UI.md#the-keys)) |
| `Navigation.RepeatDelay` | `0.4` | Seconds a direction is held in a menu before it repeats |
| `Navigation.RepeatInterval` | `0.1` | Seconds between repeats; 0: it does not repeat |
| `Icons.KeyboardMouse`, `Icons.Xbox`, `Icons.PlayStation`, `Icons.Switch` | none | The pictures of each device's keys ([Icon sets](#icon-sets)). Empty: its keys are written. A gamepad of no known type shows Xbox's |
| `Navigation.bSwapOnSwitch` | `true` | On a Switch gamepad, exchanges the bottom and right buttons in menus: Accept is on the right, as its players expect |

Edited in the Config panel, they apply at once. A `DeadZone` modifier on a mapping comes on top.

## Menus

The arrows and the gamepad move in a menu once the game opens it with `UICanvas::FocusScreen`:
[UI.md](UI.md#menus-with-the-keys-and-a-gamepad). The keys come from a mapping context like the game's, which the
UI reads before the game's actions. It is not among the contexts a controls menu lists, so a player
cannot unbind the menu's own keys.

## Prompts: which key to press

A menu or a HUD says how an action is played on the device in the player's hands, with the key they gave it:

- **In a text:** add a `UIInputTextModifier` to a `UIText` and name the action in braces. `Press {Jump}` shows
  `Press Space`, `Press A` or `Press Cross`, in the text's own font ([UIModifiers.md](UIModifiers.md#input-prompts)).
- **As a picture:** a `UIActionIcon` widget draws the key from the device's icon set ([UI.md](UI.md#action-icons)).

Both change at once when the player takes another device, uses another type of gamepad or rebinds the key.

| The action | Shows |
|---|---|
| A button | Its first key on the device: the order of the mapping context's list |
| An axis | The whole stick when it has one (`Left Stick`), else one key a way: `WASD`, `D-pad`, `A/D` |
| No key on the device | `---` in a text (`Unbound`), nothing for an icon |
| Not known | Its name as written, so a typo is seen; a text also warns once in the log |

An action is looked for in the menus' context (`UI.Accept`, `UI.Back`), then in the contexts in use, the highest
priority first, then in those the game only registered.

**Names.** A gamepad's button is called as its maker prints it: `A`, `Cross` or `B` for the bottom one. A
letter or a sign is the one printed on the player's keyboard: the `W` code reads `Z` on an AZERTY one. A letter
out of the Latin alphabet is written as on a US keyboard, since a game's font may not have it. The layout is
read when a prompt is built: one changed while the game runs shows at the next change of device or key.

### Icon sets

An `InputIconSet` is the pictures of one device: a sprite sheet, and which of its frames shows which key.

1. Import the picture and make a `SpriteSheet` of it, with a name on each frame.
2. New asset, **Input Icons**: choose the sheet, then add a line per key with its frame's name. For a
   letter, the key is the one printed on it: `Z` is the picture of a Z, whatever the layout.
3. Name the set in `Input.config`, `Icons`: `KeyboardMouse`, `Xbox`, `PlayStation` or `Switch`.

A key a set does not list is written instead, so a set may start with a few keys.

## Testing

A script needs no gamepad: `input.gamepad` plugs one in, `input.key` presses its buttons, `input.stick` and
`input.trigger` hold a value until they are moved again ([Automation.md](Automation.md#commands)).
`input.device` answers the device the game thinks is used.
`TestWorld/Tests/Gamepad.json` plays with one, `InputDevice.json` goes from a device to the other, `Prompts.json`
reads the prompts on each type of gamepad. While a script has the input, the real gamepads are not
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
- `InputDeviceTracker` finds the device from an `InputManager`, a frame at a time, and `KeyCapture` waits for a
  key: both are pure, and tested without a game. The editor's Listen runs a `KeyCapture` on an input of its
  own, fed by `IEditorUIBackend::FeedInput`: an asset's window can be an OS window the game never hears.
- `Input/Prompts` holds what a prompt says, as pure functions: `FindPromptKeys` (which keys), `LabelOf` (what each
  is called), `MakeInputPrompt` (both). The UI reads them through `IUIInputPrompts`, set on its canvas by the
  host: `GameInputPrompts` in a game, `EditorInputPrompts` in the UI panel. Its revision tells the canvas when to
  build its widgets again.
- The type of a gamepad (`EGamepadType`) comes from the maker's USB id. Through Steam Input or an XInput
  adapter, every gamepad says it is an Xbox one.

## Not there yet

Pictures inside a line of text, rumble, one gamepad per player.
