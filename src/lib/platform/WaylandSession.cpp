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

#include "platform/WaylandSession.h"

#include <cstring>
#include <cstdlib>

namespace {

bool
isSet(const char* value)
{
    return value != NULL && value[0] != '\0';
}

bool
equalIgnoreCase(const char* left, const char* right)
{
    if (left == NULL || right == NULL) {
        return false;
    }
    while (*left != '\0' && *right != '\0') {
        char a = *left;
        char b = *right;
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

WaylandBackendDecision
decision(WaylandBackendChoice choice, bool forced, const char* reason)
{
    WaylandBackendDecision result;
    result.choice = choice;
    result.forced = forced;
    result.reason = reason;
    return result;
}

} // namespace

bool
waylandDisplayNameIsWayland(const char* name)
{
    if (!isSet(name)) {
        return false;
    }
    return std::strcmp(name, "wayland") == 0
        || std::strncmp(name, "wayland-", 8) == 0
        || std::strncmp(name, "wayland:", 8) == 0;
}

bool
waylandDisplayNameIsX11(const char* name)
{
    if (!isSet(name) || waylandDisplayNameIsWayland(name)) {
        return false;
    }
    const char* colon = std::strrchr(name, ':');
    if (colon == NULL || colon[1] < '0' || colon[1] > '9') {
        return false;
    }
    return true;
}

WaylandBackendDecision
waylandDecideBackend(const WaylandSessionProbe& probe)
{
    if (equalIgnoreCase(probe.backendOverride, "x11")) {
        return decision(WaylandBackendChoice::UseX11, true,
            "BARRIER_BACKEND=x11");
    }
    if (equalIgnoreCase(probe.backendOverride, "wayland")) {
        return decision(WaylandBackendChoice::UseWayland, true,
            "BARRIER_BACKEND=wayland");
    }

    if (waylandDisplayNameIsX11(probe.requestedDisplay)) {
        return decision(WaylandBackendChoice::UseX11, true,
            "--display names an X11 display");
    }
    if (waylandDisplayNameIsWayland(probe.requestedDisplay)) {
        return decision(WaylandBackendChoice::UseWayland, true,
            "--display names a Wayland socket");
    }

    const bool haveWayland = isSet(probe.waylandDisplay);
    const bool haveX11 = isSet(probe.x11Display);
    const bool sessionIsWayland = equalIgnoreCase(probe.sessionType, "wayland");

    // The server must observe the physical pointer. This build cannot do
    // that on Wayland (it needs the InputCapture portal and libei), so an
    // X11 display, including XWayland, stays the server backend.
    if (probe.isPrimary) {
        if (haveX11) {
            return decision(WaylandBackendChoice::UseX11, false,
                "server capture uses X11; native Wayland capture is not implemented");
        }
        if (haveWayland || sessionIsWayland) {
            return decision(WaylandBackendChoice::UseWayland, false,
                "no X11 display; Wayland server cannot capture input");
        }
        return decision(WaylandBackendChoice::FailNoDisplay, false,
            "no DISPLAY or WAYLAND_DISPLAY");
    }

    // A client must inject into native Wayland windows. XWayland injection
    // does not reach them, so a Wayland session wins even when DISPLAY is set.
    if (sessionIsWayland && haveWayland) {
        return decision(WaylandBackendChoice::UseWayland, false,
            "XDG_SESSION_TYPE=wayland");
    }
    if (haveWayland && !haveX11) {
        return decision(WaylandBackendChoice::UseWayland, false,
            "WAYLAND_DISPLAY is set and DISPLAY is not");
    }
    if (haveX11) {
        return decision(WaylandBackendChoice::UseX11, false, "DISPLAY is set");
    }
    if (haveWayland) {
        return decision(WaylandBackendChoice::UseWayland, false,
            "WAYLAND_DISPLAY is set");
    }
    return decision(WaylandBackendChoice::FailNoDisplay, false,
        "no DISPLAY or WAYLAND_DISPLAY");
}

WaylandBackendDecision
waylandDecideBackendFromEnvironment(const char* requestedDisplay, bool isPrimary)
{
    WaylandSessionProbe probe;
    probe.requestedDisplay = requestedDisplay;
    probe.waylandDisplay = std::getenv("WAYLAND_DISPLAY");
    probe.x11Display = std::getenv("DISPLAY");
    probe.sessionType = std::getenv("XDG_SESSION_TYPE");
    probe.backendOverride = std::getenv("BARRIER_BACKEND");
    probe.isPrimary = isPrimary;
    return waylandDecideBackend(probe);
}
