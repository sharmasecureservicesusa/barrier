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

//! Decide X11 vs Wayland from session facts. Does not read the environment.
WaylandBackendDecision waylandDecideBackend(const WaylandSessionProbe& probe);

//! Read WAYLAND_DISPLAY, DISPLAY, XDG_SESSION_TYPE and BARRIER_BACKEND.
WaylandBackendDecision waylandDecideBackendFromEnvironment(
    const char* requestedDisplay, bool isPrimary);

//! True when \p name is "wayland", "wayland-N" or "wayland:<socket>".
bool waylandDisplayNameIsWayland(const char* name);

//! True when \p name looks like an X11 display (":0", "host:0.0").
bool waylandDisplayNameIsX11(const char* name);
