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

#include <vector>

//! Build InputCapture pointer barriers for the outer edges of \p zones.
//!
//! \p activeSides is an EDirectionMask. A barrier is emitted only for an
//! active side, and only for the part of a zone edge that is not touching
//! another zone. Positions follow the portal convention: the barrier is the
//! line along the outside of the pixels, so a 1920x1080 zone at (0,0) has a
//! bottom edge at y=1080 and a right edge at x=1920.
//!
//! The portal documentation's left-edge example uses y2=1920 for a 1080-tall
//! screen. That does not match the bottom-edge example in the same list
//! (y=1080). These barriers use the zone's real vertical span.
std::vector<WaylandPointerBarrier> waylandPointerBarriersForSides(
    const std::vector<WaylandZone>& zones, uint32_t activeSides);
