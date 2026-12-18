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

#include "platform/WaylandScreen.h"

#include "platform/IWaylandConnection.h"
#include "platform/WaylandKeyMap.h"
#include "platform/WaylandKeyState.h"
#include "platform/WaylandPointerBarriers.h"
#include "barrier/XScreen.h"
#include "base/IEventQueue.h"
#include "base/Log.h"
#include "base/TMethodEventJob.h"
#include "common/common.h"

#if HAVE_WAYLAND
#include "platform/WaylandClient.h"
#endif

#include <algorithm>

namespace {

const int kDefaultScroll = 120;

bool
hasCap(const IWaylandConnection* connection, uint32_t cap)
{
    return connection != NULL && (connection->capabilities() & cap) != 0;
}

} // namespace

WaylandScreen::WaylandScreen(bool isPrimary, int mouseScrollDelta,
        IEventQueue* events, const char* displayName) :
    PlatformScreen(events),
    m_isPrimary(isPrimary),
    m_mouseScrollDelta(mouseScrollDelta == 0 ? kDefaultScroll : mouseScrollDelta),
    m_ownConnection(true),
    m_connection(NULL),
    m_keyState(NULL),
    m_events(events),
    m_adoptedBuffer(false),
    m_x(0),
    m_y(0),
    m_w(0),
    m_h(0),
    m_xCursor(0),
    m_yCursor(0),
    m_xAccumulatedScroll(0),
    m_yAccumulatedScroll(0),
    m_activeSides(0),
    m_sequenceNumber(0),
    m_isOnScreen(isPrimary),
    m_loggedCapture(false),
    m_loggedClipboard(false),
    m_loggedHotKey(false),
    m_nextHotKey(1)
{
#if HAVE_WAYLAND
    WaylandClient* client = new WaylandClient();
    m_connection = client;
    if (!client->connect(displayName)) {
        delete client;
        m_connection = NULL;
        throw XScreenOpenFailure(
            "cannot connect to the Wayland display. "
            "Is WAYLAND_DISPLAY set, and is a compositor running?");
    }
#else
    (void)displayName;
    throw XScreenOpenFailure(
        "this Barrier build has no Wayland support (libwayland-client was missing)");
#endif
    const bool canInject = hasCap(m_connection, kWaylandCapPointerRelative)
        || hasCap(m_connection, kWaylandCapPointerAbsolute)
        || hasCap(m_connection, kWaylandCapKeyboard);
    if (!m_isPrimary && !canInject) {
        delete m_connection;
        m_connection = NULL;
        throw XScreenOpenFailure(
            "Wayland compositor offers neither zwlr_virtual_pointer_v1, "
            "zwp_virtual_keyboard_v1, nor org_kde_kwin_fake_input. "
            "GNOME needs the RemoteDesktop portal and libei, which this "
            "build does not implement yet. See doc/wayland.md.");
    }
    init();
}

WaylandScreen::WaylandScreen(bool isPrimary, int mouseScrollDelta,
        IEventQueue* events, IWaylandConnection* connection, bool ownConnection) :
    PlatformScreen(events),
    m_isPrimary(isPrimary),
    m_mouseScrollDelta(mouseScrollDelta == 0 ? kDefaultScroll : mouseScrollDelta),
    m_ownConnection(ownConnection),
    m_connection(connection),
    m_keyState(NULL),
    m_events(events),
    m_adoptedBuffer(false),
    m_x(0),
    m_y(0),
    m_w(0),
    m_h(0),
    m_xCursor(0),
    m_yCursor(0),
    m_xAccumulatedScroll(0),
    m_yAccumulatedScroll(0),
    m_activeSides(0),
    m_sequenceNumber(0),
    m_isOnScreen(isPrimary),
    m_loggedCapture(false),
    m_loggedClipboard(false),
    m_loggedHotKey(false),
    m_nextHotKey(1)
{
    init();
}

WaylandScreen::~WaylandScreen()
{
    if (m_events != NULL) {
        if (m_adoptedBuffer) {
            m_events->adoptBuffer(NULL);
        }
        m_events->removeHandler(Event::kSystem, m_events->getSystemTarget());
    }
    delete m_keyState;
    m_keyState = NULL;
    if (m_ownConnection) {
        delete m_connection;
    }
    m_connection = NULL;
}

void
WaylandScreen::init()
{
    m_keyState = new WaylandKeyState(m_events, m_connection);
    m_keyState->updateKeyMap();
    saveShape();
    if (m_events != NULL) {
        m_events->adoptHandler(Event::kSystem, m_events->getSystemTarget(),
            new TMethodEventJob<WaylandScreen>(this,
                &WaylandScreen::handleSystemEvent));
        if (m_connection != NULL) {
            IEventQueueBuffer* buffer =
                m_connection->createEventQueueBuffer(m_events);
            if (buffer != NULL) {
                m_events->adoptBuffer(buffer);
                m_adoptedBuffer = true;
            }
        }
    }
    LOG((CLOG_INFO "wayland backend: %s",
        m_connection == NULL ? "none" : m_connection->backendName()));
}

void*
WaylandScreen::getEventTarget() const
{
    return const_cast<WaylandScreen*>(this);
}

bool
WaylandScreen::getClipboard(ClipboardID, IClipboard*) const
{
    return false;
}

void
WaylandScreen::getShape(SInt32& x, SInt32& y, SInt32& width, SInt32& height) const
{
    x = m_x;
    y = m_y;
    width = m_w;
    height = m_h;
}

void
WaylandScreen::getCursorPos(SInt32& x, SInt32& y) const
{
    x = m_xCursor;
    y = m_yCursor;
}

void
WaylandScreen::reconfigure(UInt32 activeSides)
{
    m_activeSides = activeSides;
    std::vector<WaylandZone> zones;
    if (m_connection != NULL) {
        zones = waylandZonesFromOutputs(m_connection->outputs());
    }
    if (zones.empty() && m_w > 0 && m_h > 0) {
        WaylandZone zone;
        zone.id = 1;
        zone.x = m_x;
        zone.y = m_y;
        zone.width = m_w;
        zone.height = m_h;
        zones.push_back(zone);
    }
    m_barriers = waylandPointerBarriersForSides(zones, activeSides);
    LOG((CLOG_DEBUG "wayland pointer barriers: %d (active sides 0x%x)",
        static_cast<int>(m_barriers.size()), activeSides));
}

void
WaylandScreen::warpCursor(SInt32 x, SInt32 y)
{
    m_xCursor = x;
    m_yCursor = y;
    if (hasCap(m_connection, kWaylandCapPointerAbsolute)) {
        m_connection->pointerMotionAbsolute(x, y, m_x, m_y, m_w, m_h);
        m_connection->flush();
    }
}

UInt32
WaylandScreen::registerHotKey(KeyID, KeyModifierMask)
{
    if (!m_loggedHotKey) {
        LOG((CLOG_WARN "wayland hotkeys are not delivered without input capture"));
        m_loggedHotKey = true;
    }
    // Remember the registration so callers can unregister it. Nothing fires.
    return m_nextHotKey++;
}

void
WaylandScreen::unregisterHotKey(UInt32)
{
}

void
WaylandScreen::fakeInputBegin()
{
}

void
WaylandScreen::fakeInputEnd()
{
}

SInt32
WaylandScreen::getJumpZoneSize() const
{
    return 1;
}

bool
WaylandScreen::isAnyMouseButtonDown(UInt32& buttonID) const
{
    for (std::map<UInt32, bool>::const_iterator i = m_buttons.begin();
            i != m_buttons.end(); ++i) {
        if (i->second) {
            buttonID = i->first;
            return true;
        }
    }
    return false;
}

void
WaylandScreen::getCursorCenter(SInt32& x, SInt32& y) const
{
    x = m_x + (m_w / 2);
    y = m_y + (m_h / 2);
}

void
WaylandScreen::fakeMouseButton(ButtonID id, bool press)
{
    uint32_t button = waylandEvdevButton(id);
    if (button == 0 || !hasCap(m_connection, kWaylandCapPointerButton)) {
        return;
    }
    m_buttons[id] = press;
    m_connection->pointerButton(button, press);
    m_connection->flush();
}

void
WaylandScreen::fakeMouseMove(SInt32 x, SInt32 y)
{
    if (hasCap(m_connection, kWaylandCapPointerAbsolute)) {
        m_connection->pointerMotionAbsolute(x, y, m_x, m_y, m_w, m_h);
        m_connection->flush();
        m_xCursor = x;
        m_yCursor = y;
        return;
    }
    fakeMouseRelativeMove(x - m_xCursor, y - m_yCursor);
    m_xCursor = x;
    m_yCursor = y;
}

void
WaylandScreen::fakeMouseRelativeMove(SInt32 dx, SInt32 dy) const
{
    if (dx == 0 && dy == 0) {
        return;
    }
    if (!hasCap(m_connection, kWaylandCapPointerRelative)) {
        return;
    }
    m_connection->pointerMotion(static_cast<double>(dx), static_cast<double>(dy));
    m_connection->flush();
    m_xCursor += dx;
    m_yCursor += dy;
}

void
WaylandScreen::fakeMouseWheel(SInt32 xDelta, SInt32 yDelta) const
{
    if (!hasCap(m_connection, kWaylandCapPointerAxis)) {
        return;
    }
    if (yDelta != 0) {
        int notches = waylandConsumeNotches(
            m_yAccumulatedScroll, yDelta, m_mouseScrollDelta);
        // Barrier's positive vertical delta is scroll-up. Wayland's
        // vertical axis is positive downward.
        if (notches != 0) {
            m_connection->pointerAxis(kWaylandAxisVertical, -notches);
        }
    }
    if (xDelta != 0) {
        int notches = waylandConsumeNotches(
            m_xAccumulatedScroll, xDelta, m_mouseScrollDelta);
        if (notches != 0) {
            m_connection->pointerAxis(kWaylandAxisHorizontal, notches);
        }
    }
    m_connection->flush();
}

void
WaylandScreen::enable()
{
    if (m_isPrimary) {
        noteCaptureLimitation();
    }
    else if (m_w > 0 && m_h > 0) {
        fakeMouseMove(m_x + (m_w / 2), m_y + (m_h / 2));
    }
}

void
WaylandScreen::disable()
{
}

void
WaylandScreen::enter()
{
    m_isOnScreen = true;
}

bool
WaylandScreen::leave()
{
    m_isOnScreen = false;
    if (m_isPrimary) {
        noteCaptureLimitation();
        return false;
    }
    return true;
}

bool
WaylandScreen::setClipboard(ClipboardID, const IClipboard*)
{
    if (!m_loggedClipboard) {
        LOG((CLOG_DEBUG "wayland clipboard sharing is not implemented"));
        m_loggedClipboard = true;
    }
    return false;
}

void
WaylandScreen::checkClipboards()
{
}

void
WaylandScreen::openScreensaver(bool)
{
}

void
WaylandScreen::closeScreensaver()
{
}

void
WaylandScreen::screensaver(bool)
{
}

void
WaylandScreen::resetOptions()
{
}

void
WaylandScreen::setOptions(const OptionsList&)
{
}

void
WaylandScreen::setSequenceNumber(UInt32 sequenceNumber)
{
    m_sequenceNumber = sequenceNumber;
}

bool
WaylandScreen::isPrimary() const
{
    return m_isPrimary;
}

const String&
WaylandScreen::getDropTarget() const
{
    return m_dropTarget;
}

void
WaylandScreen::setDropTarget(const String& target)
{
    m_dropTarget = target;
}

const std::vector<WaylandPointerBarrier>&
WaylandScreen::pointerBarriers() const
{
    return m_barriers;
}

void
WaylandScreen::updateButtons()
{
}

IKeyState*
WaylandScreen::getKeyState() const
{
    return m_keyState;
}

void
WaylandScreen::handleSystemEvent(const Event&, void*)
{
}

void
WaylandScreen::saveShape()
{
    m_x = 0;
    m_y = 0;
    m_w = 1920;
    m_h = 1080;
    if (m_connection == NULL) {
        m_xCursor = m_x + (m_w / 2);
        m_yCursor = m_y + (m_h / 2);
        return;
    }
    std::vector<WaylandOutputInfo> outputs = m_connection->outputs();
    bool any = false;
    int32_t minX = 0;
    int32_t minY = 0;
    int32_t maxX = 0;
    int32_t maxY = 0;
    for (size_t i = 0; i < outputs.size(); ++i) {
        const WaylandOutputInfo& output = outputs[i];
        if (output.width <= 0 || output.height <= 0) {
            continue;
        }
        if (!any) {
            minX = output.x;
            minY = output.y;
            maxX = output.x + output.width;
            maxY = output.y + output.height;
            any = true;
        }
        else {
            minX = std::min(minX, output.x);
            minY = std::min(minY, output.y);
            maxX = std::max(maxX, output.x + output.width);
            maxY = std::max(maxY, output.y + output.height);
        }
    }
    if (any) {
        m_x = minX;
        m_y = minY;
        m_w = maxX - minX;
        m_h = maxY - minY;
    }
    else {
        LOG((CLOG_DEBUG "wayland reported no outputs; assuming %dx%d", m_w, m_h));
    }
    m_xCursor = m_x + (m_w / 2);
    m_yCursor = m_y + (m_h / 2);
    LOG((CLOG_DEBUG "wayland screen shape: %d,%d %dx%d", m_x, m_y, m_w, m_h));
}

void
WaylandScreen::noteCaptureLimitation() const
{
    if (m_loggedCapture) {
        return;
    }
    m_loggedCapture = true;
    LOG((CLOG_PRINT
        "Wayland is active, but Barrier cannot capture the keyboard or pointer "
        "on Wayland yet. Server mode needs the xdg-desktop-portal InputCapture "
        "interface and libei. Client mode (injecting input) is implemented. "
        "See doc/wayland.md."));
}
