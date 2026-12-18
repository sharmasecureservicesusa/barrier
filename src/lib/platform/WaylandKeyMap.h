/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2026 Barrier contributors
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "barrier/key_types.h"
#include "barrier/mouse_types.h"

#include <cstdint>

namespace barrier {
class KeyMap;
}

//! Linux evdev codes used by the Wayland backends. Values match
//! linux/input-event-codes.h so tests and compositors agree without that
//! header (it is not present on every UNIX Barrier builds for).
static const uint16_t kWaylandKeyA = 30;
static const uint16_t kWaylandKeyEnter = 28;
static const uint16_t kWaylandKeyLeft = 105;
static const uint16_t kWaylandKeyLeftShift = 42;
static const uint16_t kWaylandBtnLeft = 0x110;
static const uint16_t kWaylandBtnRight = 0x111;
static const uint16_t kWaylandBtnMiddle = 0x112;

//! wl_pointer.axis. Positive is down (vertical) or right (horizontal).
static const uint32_t kWaylandAxisVertical = 0;
static const uint32_t kWaylandAxisHorizontal = 1;

//! evdev code for a Barrier KeyID, or 0 when this US map does not know it.
uint16_t waylandEvdevKeycode(KeyID id);

//! XKB keycode for a virtual keyboard keymap that includes "evdev".
//! That keymap numbers keys as evdev + 8. Returns 0 when \p id is unknown.
uint32_t waylandXkbKeycode(KeyID id);

//! evdev BTN_* code for a Barrier mouse button, or 0.
uint32_t waylandEvdevButton(ButtonID id);

//! Fill \p keyMap with a US QWERTY map whose buttons are evdev codes.
void waylandPopulateKeyMap(barrier::KeyMap& keyMap);

//! Fold \p delta into \p accumulated and return how many whole notches
//! (of \p notchSize barrier units, usually 120) are ready to send.
//! Positive barrier notches are scroll-up / scroll-right, matching X11.
int waylandConsumeNotches(int& accumulated, int delta, int notchSize);
