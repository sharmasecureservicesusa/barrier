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

#include "platform/WaylandTypes.h"

#include <cstdint>
#include <vector>

class IEventQueue;
class IEventQueueBuffer;

//! Compositor connection used by WaylandScreen.
/*!
Injection methods are safe to call from a const screen method: they mutate
the remote compositor, not the screen. Coordinates for absolute motion are
global logical pixels. \p width and \p height are the screen size and
\p originX / \p originY its top-left corner. The wlroots virtual pointer
protocol wants a position in 0..extent, so the real client subtracts the
origin. KDE fake input wants global pixels.
*/
class IWaylandConnection {
public:
    virtual ~IWaylandConnection() { }

    virtual const char* backendName() const = 0;
    virtual uint32_t capabilities() const = 0;
    virtual std::vector<WaylandOutputInfo> outputs() const = 0;

    virtual void pointerMotion(double dx, double dy) = 0;
    virtual void pointerMotionAbsolute(int32_t globalX, int32_t globalY,
        int32_t originX, int32_t originY, int32_t width, int32_t height) = 0;
    virtual void pointerButton(uint32_t evdevButton, bool press) = 0;
    //! \p discrete is in Wayland axis direction (positive down or right).
    virtual void pointerAxis(uint32_t axis, int discrete) = 0;
    //! \p evdevKey is a linux KEY_* code, not an XKB keycode.
    virtual void keyboardKey(uint32_t evdevKey, bool press) = 0;
    virtual void flush() = 0;

    //! Event-queue buffer that dispatches the Wayland socket, or NULL when
    //! this connection has no file descriptor (tests).
    virtual IEventQueueBuffer* createEventQueueBuffer(IEventQueue* events) = 0;
};
