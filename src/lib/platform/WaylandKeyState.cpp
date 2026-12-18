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

#include "platform/WaylandKeyState.h"

#include "platform/IWaylandConnection.h"
#include "platform/WaylandKeyMap.h"
#include "platform/WaylandTypes.h"
#include "base/Log.h"

WaylandKeyState::WaylandKeyState(IEventQueue* events, IWaylandConnection* connection) :
    KeyState(events),
    m_connection(connection)
{
}

WaylandKeyState::~WaylandKeyState()
{
}

bool
WaylandKeyState::fakeCtrlAltDel()
{
    // There is no secure attention sequence on Wayland for a normal client.
    return false;
}

KeyModifierMask
WaylandKeyState::pollActiveModifiers() const
{
    // A virtual keyboard does not report the session's modifier state.
    // Shadowed state from synthesized keys is the best view we have.
    return getActiveModifiers();
}

SInt32
WaylandKeyState::pollActiveGroup() const
{
    return 0;
}

void
WaylandKeyState::pollPressedKeys(KeyButtonSet&) const
{
}

void
WaylandKeyState::getKeyMap(barrier::KeyMap& keyMap)
{
    waylandPopulateKeyMap(keyMap);
}

void
WaylandKeyState::fakeKey(const Keystroke& keystroke)
{
    if (keystroke.m_type != Keystroke::kButton) {
        return;
    }
    if (keystroke.m_data.m_button.m_repeat) {
        // The compositor repeats keys from the press. A second press would
        // look like a stuck key to zwp_virtual_keyboard.
        return;
    }
    if (m_connection == NULL ||
        (m_connection->capabilities() & kWaylandCapKeyboard) == 0) {
        LOG((CLOG_DEBUG1 "wayland keyboard injection is not available"));
        return;
    }
    m_connection->keyboardKey(keystroke.m_data.m_button.m_button,
        keystroke.m_data.m_button.m_press);
    m_connection->flush();
}
