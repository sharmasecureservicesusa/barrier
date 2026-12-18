# Wayland support

Barrier can inject keyboard and pointer events into a Wayland session. It
cannot yet capture the physical keyboard and pointer on Wayland, which is
what server mode needs. That split is a property of Wayland, not an
oversight in the X11 backend: a normal client is not allowed to grab the
seat the way `XGrabPointer` does.

Tracked upstream as [debauchee/barrier#109](https://github.com/debauchee/barrier/issues/109).

## What works

On a compositor that advertises one of these protocols, `barrierc` injects
input into the Wayland session:

| Protocol | Compositors | Pointer | Keyboard |
| --- | --- | --- | --- |
| `zwlr_virtual_pointer_v1` | Sway, Hyprland, Wayfire, labwc, other wlroots compositors. KWin also implements it. | relative motion, absolute motion, buttons, wheel | |
| `zwp_virtual_keyboard_v1` | The same wlroots compositors, and KWin | | US QWERTY via an evdev XKB keymap. Key codes on the wire are evdev + 8. |
| `org_kde_kwin_fake_input` | KWin / Plasma | motion, buttons, wheel. Absolute motion from protocol version 3. | evdev key codes from version 4, after an `authenticate` request |

When both wlroots protocols and KDE fake input are present, Barrier prefers
the wlroots pair and uses fake input only to fill a gap (for example a
keyboard when no virtual keyboard manager was bound).

Screen geometry comes from `wl_output` (mode size divided by the integer
scale). The union of the outputs is the screen Barrier reports to the server.

## What does not work yet

* **Server capture.** Watching the real pointer and keyboard, and the edge
  barriers that switch machines, needs the
  [InputCapture](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.InputCapture.html)
  portal plus [libei](https://gitlab.freedesktop.org/libinput/libei). GNOME
  and Plasma expose that portal. This build does not speak it. The barrier
  geometry the portal would be given is implemented and tested
  (`waylandPointerBarriersForSides`): outer edges only, shared edges between
  monitors are omitted, and a partial overlap keeps the uncovered segment.
* **GNOME injection.** Mutter does not advertise the wlroots or KDE protocols.
  GNOME injection goes through the RemoteDesktop portal and libei as well.
  On GNOME, Barrier logs the reason and falls back to X11 (XWayland) when
  `DISPLAY` is set. XWayland injection does not reach native Wayland windows.
* **Clipboard, drag and drop, screen saver, hotkeys.** Not implemented on the
  Wayland backend. Hotkey registration succeeds locally but never fires,
  because nothing is captured.
* **Non-US layouts and keys outside the built-in map.** The virtual keyboard
  is given a `pc+us` keymap, and Barrier translates KeyIDs with a US evdev
  table. Characters that are not in that table are dropped.
* **Fractional scale and `xdg-output`.** Positions use `wl_output` only.

A Wayland **server** (`barriers`) keeps using X11 when `DISPLAY` is set,
including under XWayland, and logs why. Forcing Wayland with no X11 display
starts a screen that can report geometry but whose `leave()` fails, so the
pointer never switches machines. The log line points back at this file.

## How a backend is chosen

`createUnixPlatformScreen` asks `waylandDecideBackend`:

1. `BARRIER_BACKEND=x11` or `BARRIER_BACKEND=wayland` wins.
2. `--display :0` (anything that looks like an X11 display) selects X11.
   `--display wayland-0` or `--display wayland:<socket>` selects Wayland.
3. Otherwise a **client** on `XDG_SESSION_TYPE=wayland` with `WAYLAND_DISPLAY`
   set uses Wayland, even if XWayland also set `DISPLAY`.
4. A **server** uses X11 whenever `DISPLAY` is set, because capture is not
   implemented.
5. If the Wayland connection fails, or the compositor offers no injection
   protocol, a client falls back to X11 when `DISPLAY` is set and the choice
   was not forced. A forced choice is not overwritten.

## Protocols

The XML files under `src/lib/platform/protocols/` are upstream definitions.
CMake runs `wayland-scanner` when `pkg-config` finds `wayland-client` and
`wayland-scanner` is on `PATH`. The generated C is not committed.

## Tests

`unittests` covers backend selection, the US evdev map, wheel-notch
accumulation, pointer-barrier geometry (including a shared edge and a partial
overlap), and `WaylandScreen` injection through a fake connection.

`WaylandClientTests.injectsPointerAndKeyboardIntoARealSocket` is built when
Wayland support is compiled in. It hosts a small `libwayland-server`
compositor on a private `XDG_RUNTIME_DIR`, advertises `wl_output`, `wl_seat`,
`zwlr_virtual_pointer_manager_v1` and `zwp_virtual_keyboard_manager_v1`, and
checks that a real `WaylandClient` delivers absolute and relative motion, a
button, an XKB keymap, and keycode `KEY_A + 8`.
