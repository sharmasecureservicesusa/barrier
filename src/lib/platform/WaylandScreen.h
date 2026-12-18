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

#include "barrier/PlatformScreen.h"
#include "platform/WaylandTypes.h"

#include <map>
#include <vector>

class IWaylandConnection;
class WaylandKeyState;

//! Wayland screen.
/*!
Secondary screens inject pointer and keyboard events through whatever the
compositor offers: zwlr_virtual_pointer_v1 plus zwp_virtual_keyboard_v1, or
org_kde_kwin_fake_input. Primary screens can read output geometry and can
compute InputCapture pointer barriers, but they cannot yet capture the real
pointer. See doc/wayland.md.
*/
class WaylandScreen : public PlatformScreen {
public:
    //! Connect to \p displayName. Throws XScreenOpenFailure on failure.
    //! A secondary screen also fails when the compositor offers no injection
    //! protocol. A primary screen stays open so the limitation can be logged.
    WaylandScreen(bool isPrimary, int mouseScrollDelta, IEventQueue* events,
        const char* displayName);

    //! Use an existing connection. \p ownConnection deletes it in the d'tor.
    WaylandScreen(bool isPrimary, int mouseScrollDelta, IEventQueue* events,
        IWaylandConnection* connection, bool ownConnection);

    virtual ~WaylandScreen();

    virtual void* getEventTarget() const;
    virtual bool getClipboard(ClipboardID id, IClipboard*) const;
    virtual void getShape(SInt32& x, SInt32& y, SInt32& width, SInt32& height) const;
    virtual void getCursorPos(SInt32& x, SInt32& y) const;

    virtual void reconfigure(UInt32 activeSides);
    virtual void warpCursor(SInt32 x, SInt32 y);
    virtual UInt32 registerHotKey(KeyID key, KeyModifierMask mask);
    virtual void unregisterHotKey(UInt32 id);
    virtual void fakeInputBegin();
    virtual void fakeInputEnd();
    virtual SInt32 getJumpZoneSize() const;
    virtual bool isAnyMouseButtonDown(UInt32& buttonID) const;
    virtual void getCursorCenter(SInt32& x, SInt32& y) const;

    virtual void fakeMouseButton(ButtonID id, bool press);
    virtual void fakeMouseMove(SInt32 x, SInt32 y);
    virtual void fakeMouseRelativeMove(SInt32 dx, SInt32 dy) const;
    virtual void fakeMouseWheel(SInt32 xDelta, SInt32 yDelta) const;

    virtual void enable();
    virtual void disable();
    virtual void enter();
    virtual bool leave();
    virtual bool setClipboard(ClipboardID, const IClipboard*);
    virtual void checkClipboards();
    virtual void openScreensaver(bool notify);
    virtual void closeScreensaver();
    virtual void screensaver(bool activate);
    virtual void resetOptions();
    virtual void setOptions(const OptionsList& options);
    virtual void setSequenceNumber(UInt32);
    virtual bool isPrimary() const;

    virtual const String& getDropTarget() const;
    virtual void setDropTarget(const String&);

    //! Barriers from the last reconfigure. Empty until then.
    const std::vector<WaylandPointerBarrier>& pointerBarriers() const;

protected:
    virtual void updateButtons();
    virtual IKeyState* getKeyState() const;
    virtual void handleSystemEvent(const Event&, void*);

private:
    void init();
    void saveShape();
    void noteCaptureLimitation() const;

    bool m_isPrimary;
    int m_mouseScrollDelta;
    bool m_ownConnection;
    IWaylandConnection* m_connection;
    WaylandKeyState* m_keyState;
    IEventQueue* m_events;
    bool m_adoptedBuffer;

    SInt32 m_x;
    SInt32 m_y;
    SInt32 m_w;
    SInt32 m_h;
    mutable SInt32 m_xCursor;
    mutable SInt32 m_yCursor;
    mutable int m_xAccumulatedScroll;
    mutable int m_yAccumulatedScroll;

    UInt32 m_activeSides;
    std::vector<WaylandPointerBarrier> m_barriers;
    UInt32 m_sequenceNumber;
    bool m_isOnScreen;
    mutable bool m_loggedCapture;
    mutable bool m_loggedClipboard;
    mutable bool m_loggedHotKey;
    std::map<UInt32, bool> m_buttons;
    UInt32 m_nextHotKey;
    String m_dropTarget;
};
