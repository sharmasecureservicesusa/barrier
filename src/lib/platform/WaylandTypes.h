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

#include <cstdint>
#include <string>
#include <vector>

//! One wl_output, in logical pixels.
struct WaylandOutputInfo {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    int32_t scale;
    std::string name;
};

//! Capabilities of the connected compositor's injection protocols.
enum WaylandCapability {
    kWaylandCapPointerRelative = 1u << 0,
    kWaylandCapPointerAbsolute = 1u << 1,
    kWaylandCapPointerButton   = 1u << 2,
    kWaylandCapPointerAxis     = 1u << 3,
    kWaylandCapKeyboard        = 1u << 4
};

//! Which platform backend createUnixPlatformScreen should open.
enum class WaylandBackendChoice {
    UseX11,
    UseWayland,
    FailNoDisplay
};

//! Inputs to the pure backend decision. Null and empty strings mean unset.
struct WaylandSessionProbe {
    const char* requestedDisplay;
    const char* waylandDisplay;
    const char* x11Display;
    const char* sessionType;
    const char* backendOverride;
    bool isPrimary;
};

struct WaylandBackendDecision {
    WaylandBackendChoice choice;
    //! True when BARRIER_BACKEND or --display explicitly selected the backend.
    bool forced;
    const char* reason;
};

//! A portal InputCapture zone. Coordinates are global logical pixels.
struct WaylandZone {
    uint32_t id;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
};

//! One pointer barrier in the InputCapture position format (x1,y1)-(x2,y2).
struct WaylandPointerBarrier {
    uint32_t id;
    uint32_t zoneId;
    int32_t x1;
    int32_t y1;
    int32_t x2;
    int32_t y2;
    //! EDirection value for the screen edge this barrier sits on.
    uint32_t side;
};

inline std::vector<WaylandZone>
waylandZonesFromOutputs(const std::vector<WaylandOutputInfo>& outputs)
{
    std::vector<WaylandZone> zones;
    uint32_t id = 1;
    for (size_t i = 0; i < outputs.size(); ++i) {
        const WaylandOutputInfo& output = outputs[i];
        if (output.width <= 0 || output.height <= 0) {
            continue;
        }
        WaylandZone zone;
        zone.id = id++;
        zone.x = output.x;
        zone.y = output.y;
        zone.width = output.width;
        zone.height = output.height;
        zones.push_back(zone);
    }
    return zones;
}
