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

#include "platform/UnixScreen.h"

#include "platform/WaylandScreen.h"
#include "platform/WaylandSession.h"
#include "platform/XWindowsImpl.h"
#include "platform/XWindowsScreen.h"
#include "barrier/XScreen.h"
#include "base/Log.h"

#include <cstdlib>
#include <string>

namespace {

const char*
choiceName(WaylandBackendChoice choice)
{
    switch (choice) {
    case WaylandBackendChoice::UseWayland:
        return "wayland";
    case WaylandBackendChoice::UseX11:
        return "x11";
    case WaylandBackendChoice::FailNoDisplay:
        return "none";
    }
    return "none";
}

bool
haveX11Display()
{
    const char* display = std::getenv("DISPLAY");
    return display != NULL && display[0] != '\0';
}

} // namespace

IPlatformScreen*
createUnixPlatformScreen(const char* displayName, bool isPrimary,
    bool disableXInitThreads, int mouseScrollDelta, IEventQueue* events)
{
    WaylandBackendDecision decision =
        waylandDecideBackendFromEnvironment(displayName, isPrimary);
    LOG((CLOG_INFO "display backend: %s (%s)",
        choiceName(decision.choice), decision.reason));

    if (decision.choice == WaylandBackendChoice::FailNoDisplay) {
        throw XScreenOpenFailure(std::string("no display: ") + decision.reason);
    }

    if (decision.choice == WaylandBackendChoice::UseWayland) {
        try {
            return new WaylandScreen(isPrimary, mouseScrollDelta, events, displayName);
        }
        catch (XBase& e) {
            if (decision.forced || !haveX11Display()) {
                throw;
            }
            LOG((CLOG_WARN "Wayland backend failed (%s); falling back to X11", e.what()));
        }
    }

    const char* x11Name = displayName;
    if (waylandDisplayNameIsWayland(displayName)) {
        x11Name = NULL;
    }
    return new XWindowsScreen(
        new XWindowsImpl(),
        x11Name,
        isPrimary,
        disableXInitThreads,
        mouseScrollDelta,
        events);
}
