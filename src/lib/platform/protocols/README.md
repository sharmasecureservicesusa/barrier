# Vendored Wayland protocol definitions

These XML files are the upstream protocol definitions Barrier uses to inject
input on Wayland. They are not Barrier source. `wayland-scanner` turns them
into C bindings at configure time when `libwayland` is available.

| File | Upstream | License |
| --- | --- | --- |
| `wlr-virtual-pointer-unstable-v1.xml` | [wlroots/wlr-protocols](https://gitlab.freedesktop.org/wlroots/wlr-protocols) | MIT |
| `virtual-keyboard-unstable-v1.xml` | wayland-protocols `virtual-keyboard-unstable-v1` (copy from the Hyprland protocol mirror of the upstream file) | MIT |
| `fake-input.xml` | [KDE plasma-wayland-protocols](https://invent.kde.org/libraries/plasma-wayland-protocols) `org_kde_kwin_fake_input` | LGPL-2.1-or-later |

`fake-input.xml` is included under GPL-2.0, which LGPL-2.1 section 3 permits
by applying the terms of the ordinary GPL version 2 to this copy. The generated
bindings are compiled into Barrier, which is GPL-2.0.
