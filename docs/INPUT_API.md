# Input API

`Pads`, `Keyboard`, `Mouse`.

P.S.: *Italic* parameters refer to optional parameters.

## Pads module

**Buttons list:**
* `Pads.SELECT`
* `Pads.START`
* `Pads.UP`
* `Pads.RIGHT`
* `Pads.DOWN`
* `Pads.LEFT`
* `Pads.TRIANGLE`
* `Pads.CIRCLE`
* `Pads.CROSS`
* `Pads.SQUARE`
* `Pads.L1`
* `Pads.R1`
* `Pads.L2`
* `Pads.R2`
* `Pads.L3`
* `Pads.R3`

`let pad = Pads.get(*port*)` - Returns a pad object:

**Properties:**
* `pad.btns` - Button state on the current check.
* `pad.old_btns` - Button state on the last check.
* `pad.lx` - Left analog horizontal position (left = -127, default = 0, right = 128).
* `pad.ly` - Left analog vertical position (up = -127, default = 0, down = 128).
* `pad.rx` - Right analog horizontal position (left = -127, default = 0, right = 128).
* `pad.ry` - Right analog vertical position (up = -127, default = 0, down = 128).
* `pad.old_lx`, `pad.old_ly`, `pad.old_rx`, `pad.old_ry` - Stick positions on the last check, like `old_btns` for the buttons.

![analog_graph](https://user-images.githubusercontent.com/47725160/154816009-99d7e5da-badf-409b-9a3b-3618fd372f09.png)

**Methods:**
* `update()` - Updates all pads pressed and stick positions data.
* `pressed(button)` - Checks if a button is being pressed (continuously).
* `justPressed(button)` - Checks if a button was pressed only once.
* `setEventHandler()` - Sets the pad object to listen to events defined by `Pads.newEvent`, so it doesn't need to be updated.

* `let event_id = Pads.newEvent(button, kind, function)` - Creates an asynchronous pad event, returns the event id. Remember to set the pad object event handler first!
* Pad event kinds:
  * `Pads.PRESSED`
  * `Pads.JUST_PRESSED`
  * `Pads.NONPRESSED`
* `Pads.deleteEvent(event_id)` - Deletes the event created by `Pads.newEvent`.
* `let type = Pads.getType(*port*)` - Gets the gamepad type reported at mode-table slot 0 (usually its baseline digital identity, not necessarily what's active right now).
* `let type = Pads.getActiveType(*port*)` - Gets the gamepad type currently active (reflects `Pads.setMode()` changes and the pad's own Analog/Select-button toggling).
* Pad Types:
  * `Pads.TYPE_DIGITAL`
  * `Pads.TYPE_ANALOG`
  * `Pads.TYPE_DUALSHOCK`
  * Special controllers: `Pads.TYPE_NEJICON` (neGcon), `Pads.TYPE_JOGCON`, `Pads.TYPE_EX_JOGCON`, `Pads.TYPE_EX_TSURICON` (fishing controller), `Pads.TYPE_KONAMIGUN` and `Pads.TYPE_NAMCOGUN` (light guns). They are reported, but their extra inputs are not decoded.

* `Pads.setMode(*port*, mode, lock)` - Forces the gamepad's digital/analog mode and whether the player can change it themselves (e.g. via the Analog button). `mode` is `Pads.MMODE_DIGITAL` or `Pads.MMODE_DUALSHOCK`; `lock` is a boolean (true = user can't toggle mode, false = unlocked). Switching to `MMODE_DUALSHOCK` on a pad that doesn't support it is simply rejected by the pad — check `Pads.getActiveType()` afterwards if you need to confirm it took effect. Note this only sets the basic digital/analog mode — it doesn't by itself negotiate pressure-sensitive buttons or rumble, which the engine already does automatically at connect time for capable pads.

* `let press = Pads.getPressure(*port*, button)` - Get button pressure level.
* `Pads.rumble(port, big, small)` - Rumble your gamepad.
* `Pads.setLED(port, r, g, b)` / `Pads.setLED(r, g, b)` - Sets the light bar color (0–255 per channel) of a DualShock 3/4 connected through USB or Bluetooth (pad emulation). The port defaults to 0. Does nothing on original PS2 pads.
* `let state = Pads.getState(port = 0)` - Low-level connection state of the pad driver: `Pads.STATE_DISCONN`, `STATE_FINDPAD`, `STATE_FINDCTP1`, `STATE_EXECCMD`, `STATE_STABLE` (ready) or `STATE_ERROR`. `Pads.isActive()` is usually enough.
* `let count = Pads.getConnectedCount()` – Returns the number of gamepads currently connected.
* `let ports = Pads.getConnected()` – Returns an array containing the ports of all connected gamepads. Example: `[0]`, `[1]`, or `[0, 1]`.
* `let active = Pads.isActive(port)` – Checks whether the specified port is active and ready to receive input.

## Remote module

The DVD remote (the IR dongle on a fat PS2, or the receiver built into a slim). It needs the `rmman` IOP module, and the remote shows up on port 1 (controller port 2).

```js
IOP.loadModule("rmman");
Remote.init();
const remote = Remote.get(1);

remote.update();
if (remote.justPressed(Remote.DVD_PLAY)) { /* ... */ }
```

* `Remote.init()` / `Remote.deinit()` – Opens or closes the remote driver.
* `let remote = Remote.get(port = 1)` – Returns a remote object for the port.
* `Remote.isActive(port = 1)` – Checks whether a remote receiver answers on the port.

**Remote object:**

* `update()` – Reads the receiver. Call it once per frame before checking buttons.
* `pressed(button)` – `true` while `button` is held.
* `justPressed(button)` – `true` only on the update where `button` went down.
* `released()` – `true` when no button is held.
* `button` – Code of the button held on the last update (`Remote.RELEASED` or `Remote.IDLE` when none).
* `old_button` – `button` from the update before, to detect changes yourself.
* `status` – Driver status: `Remote.INIT`, `READY`, `KEYPRESSED` or `NOREMOTE`.

**Buttons** (all on `Remote`):

* DVD keys: `DVD_ZERO`, `DVD_ONE`, `DVD_TWO`, `DVD_THREE`, `DVD_FOUR`, `DVD_FIVE`, `DVD_SIX`, `DVD_SEVEN`, `DVD_EIGHT`, `DVD_NINE`, `DVD_ENTER`, `DVD_BROWSE`, `DVD_SET`, `DVD_RETURN`, `DVD_CLEAR`, `DVD_SOURCE`, `DVD_CHUP`, `DVD_CHDOWN`, `DVD_REC`, `DVD_TITLE`, `DVD_MENU`, `DVD_PROGRAM`, `DVD_TIME`, `DVD_ATOB`, `DVD_REPEAT`, `DVD_PREV`, `DVD_NEXT`, `DVD_PLAY`, `DVD_STOP`, `DVD_PAUSE`, `DVD_SCAN_BACK`, `DVD_SCAN_FORW`, `DVD_SHUFFLE`, `DVD_STEP_BACK`, `DVD_STEP_FORWARD`, `DVD_SLOW_BACK`, `DVD_SLOW_FORW`, `DVD_DISPLAY`, `DVD_SUBTITLE`, `DVD_SUBTITLE_ON_OFF`, `DVD_AUDIO`, `DVD_ANGLE`, `DVD_UP`, `DVD_DOWN`, `DVD_LEFT`, `DVD_RIGHT`, `DVD_OPEN_CLOSE`, `DVD_POWER`, `DVD_SEARCH_MODE`, `DVD_SET_UP`.
* PS2 keys of the official remote: `PS2_SELECT`, `PS2_L3`, `PS2_R3`, `PS2_START`, `PS2_UP`, `PS2_RIGHT`, `PS2_DOWN`, `PS2_LEFT`, `PS2_L2`, `PS2_R2`, `PS2_L1`, `PS2_R1`, `PS2_TRIANGLE`, `PS2_CIRCLE`, `PS2_CROSS`, `PS2_SQUARE`, `PS2_POWER`, `PS2_EJECT`, `PS2_RESET`, `PS2_POWERON`, `PS2_POWEROFF`, `PS2_NOLIGHT`.

See [examples/remote](../examples/remote/main.js) for a working sample.

## Keyboard module

* `Keyboard.init()` - Initialize keyboard routines.
* `let c = Keyboard.get()` - Get keyboard current char, translated to ASCII by the active keymap. Modifier keys (Ctrl/Shift/Alt/GUI) and non-printable keys (arrows, F1-F12, Insert/Delete/Home/End/PgUp/PgDn, ...) have no ASCII representation and are silently dropped in this mode — use `Keyboard.getRaw()` for those.
* `Keyboard.setRepeatRate(msec)` - Set keyboard repeat rate.
* `Keyboard.setBlockingMode(mode)` - Sets keyboard to block (or not) the thread waiting for the next key to be pressed.
* `Keyboard.setReadMode(mode)` - Switches between `Keyboard.READMODE_NORMAL` (default, ASCII via `Keyboard.get()`) and `Keyboard.READMODE_RAW` (raw USB HID events via `Keyboard.getRaw()`).
* `let event = Keyboard.getRaw()` - Reads one raw key event (only valid in `READMODE_RAW`), or null if none is pending. Returns `{ code, pressed }`, where `code` is the raw USB HID Keyboard/Keypad Usage Page (0x07) code and `pressed` is true on key-down, false on key-up. Modifier keys are reported as ordinary events in this range: `Keyboard.KEY_LEFT_CTRL`, `KEY_LEFT_SHIFT`, `KEY_LEFT_ALT`, `KEY_LEFT_GUI`, `KEY_RIGHT_CTRL`, `KEY_RIGHT_SHIFT`, `KEY_RIGHT_ALT`, `KEY_RIGHT_GUI`.
* `Keyboard.setKeymap(keymap, shiftKeymap, *keycap*)` - Replaces the whole ASCII translation table used in normal read mode (e.g. to switch keyboard language). `keymap` and `shiftKeymap` are required ArrayBuffers of `Keyboard.KEYMAP_SIZE` (256) bytes, indexed by USB HID usage code; `keycap` is an optional 256-byte ArrayBuffer of booleans marking which keys are affected by Caps Lock. There's no way to patch a single key — always pass full tables. See `examples/keyboard/main.js` for a worked example.
* `Keyboard.resetKeymap()` - Restores the default keymap baked into `ps2kbd.irx`.
* `Keyboard.deinit()` - Destroy keyboard routines.

## Mouse module

* `Mouse.init()` - Initialize mouse routines.
* `let mouse = Mouse.get()` - Returns mouse actual properties on the object format below:
  * `mouse.x`
  * `mouse.y`
  * `mouse.wheel`
  * `mouse.buttons` — bitmask, compare against `Mouse.BTN1`/`BTN2`/`BTN3` and `Mouse.BTN1_DBL`/`BTN2_DBL`/`BTN3_DBL`
* `Mouse.setBoundary(minx, maxx, miny, maxy)` - Set mouse x and y bounds (only relevant in `Mouse.READMODE_ABS`).
* `let bounds = Mouse.getBoundary()` - Returns the current bounds as `{ minX, maxX, minY, maxY }`.
* `let mode = Mouse.getMode()` - Get mouse mode, one of `Mouse.READMODE_DIFF` (relative movement) or `Mouse.READMODE_ABS` (absolute position).
* `Mouse.setMode(mode)` - Set mouse mode.
* `let accel = Mouse.getAccel()` - Get mouse acceleration.
* `Mouse.setAccel(val)` - Set mouse acceleration.
* `Mouse.setPosition(x, y)` - Set mouse pointer position.
* `let thres = Mouse.getThreshold()` - Get the movement threshold (in mickeys) before a move is reported.
* `Mouse.setThreshold(thres)` - Set the movement threshold.
* `let msec = Mouse.getDoubleClickTime()` - Get the max interval between clicks counted as a double-click, in milliseconds.
* `Mouse.setDoubleClickTime(msec)` - Set the double-click interval.
* `let version = Mouse.getVersion()` - Get the `ps2mouse.irx` driver version.
* `let mask = Mouse.enumerate()` - Returns a driver-defined bitmask describing the connected mice (see ps2sdk's `PS2MouseEnum`; not validated against real hardware here).
* `Mouse.reset()` - Resets the mouse driver state (already called once internally by `Mouse.init()`).

## Webcam module

USB camera (EyeToy), a thin wrapper over the PS2SDK `ps2cam` driver. It is only built with `STATIC_CAMERA=1`, which produces `athena_cam.elf` (see [Building](BUILDING_ATHENA.md)). The module is `Webcam` in both JS and Lua; `Camera` is the [3D camera](RENDER_3D_API.md#camera).

* `Webcam.init(mode = 0)` – Starts the driver.
* `Webcam.count()` – Number of cameras connected.
* `let dev = Webcam.open(index = 0)` – Opens a camera and returns its device id (negative on error).
* `Webcam.close(dev)`
* `Webcam.getStatus(dev)` – Driver status code of the device.
* `Webcam.setBandwidth(dev, bandwidth)` – Selects the USB bandwidth setting, which limits resolution and frame rate.
* `Webcam.setLED(dev, mode)` – Turns the camera LED off (`0`) or on (`1`).
* `Webcam.setConfig(dev [, width, height [, x, y [, framerate [, hdiv, vdiv]]]])` – Capture size (default 640x480), offset (0, 0), frame rate (30) and dividers (0, 0). Each group is optional, but needs the groups before it.
* `Webcam.readPacket(dev)` – Reads the next packet and returns the driver's result code. The frame data stays in the driver; this module does not expose it to scripts yet.

Every function except `init`, `count` and `setConfig` returns the driver's result code (negative on error).
