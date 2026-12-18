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

#include "barrier/KeyState.h"

class IWaylandConnection;

//! Key state for a Wayland client. Buttons in the map are evdev codes.
class WaylandKeyState : public KeyState {
public:
    WaylandKeyState(IEventQueue* events, IWaylandConnection* connection);
    virtual ~WaylandKeyState();

    virtual bool fakeCtrlAltDel();
    virtual KeyModifierMask pollActiveModifiers() const;
    virtual SInt32 pollActiveGroup() const;
    virtual void pollPressedKeys(KeyButtonSet& pressedKeys) const;

protected:
    virtual void getKeyMap(barrier::KeyMap& keyMap);
    virtual void fakeKey(const Keystroke& keystroke);

private:
    IWaylandConnection* m_connection;
};
