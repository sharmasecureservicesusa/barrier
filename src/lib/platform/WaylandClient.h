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

#include "platform/IWaylandConnection.h"

#include <string>
#include <vector>

struct wl_display;
struct wl_registry;
struct wl_seat;
struct wl_output;
struct zwlr_virtual_pointer_manager_v1;
struct zwlr_virtual_pointer_v1;
struct zwp_virtual_keyboard_manager_v1;
struct zwp_virtual_keyboard_v1;
struct org_kde_kwin_fake_input;

class WaylandEventQueueBuffer;

//! libwayland client. Speaks wlroots virtual input and KDE fake input.
class WaylandClient : public IWaylandConnection {
public:
    WaylandClient();
    virtual ~WaylandClient();

    //! \p displayName is NULL, "", "wayland", "wayland-N" or "wayland:name".
    //! NULL uses the default (WAYLAND_DISPLAY). Returns false on failure.
    struct Output {
        uint32_t globalName;
        wl_output* output;
        int32_t x;
        int32_t y;
        int32_t width;
        int32_t height;
        int32_t scale;
        std::string name;
    };

    bool connect(const char* displayName);
    void disconnect();

    static void onGlobal(void* data, wl_registry* registry, uint32_t name,
        const char* interface, uint32_t version);
    static void onGlobalRemove(void* data, wl_registry* registry, uint32_t name);

    // IWaylandConnection
    virtual const char* backendName() const;
    virtual uint32_t capabilities() const;
    virtual std::vector<WaylandOutputInfo> outputs() const;
    virtual void pointerMotion(double dx, double dy);
    virtual void pointerMotionAbsolute(int32_t globalX, int32_t globalY,
        int32_t originX, int32_t originY, int32_t width, int32_t height);
    virtual void pointerButton(uint32_t evdevButton, bool press);
    virtual void pointerAxis(uint32_t axis, int discrete);
    virtual void keyboardKey(uint32_t evdevKey, bool press);
    virtual void flush();
    virtual IEventQueueBuffer* createEventQueueBuffer(IEventQueue* events);

    // Used by WaylandEventQueueBuffer. prepareRead() is false when the
    // display already has pending events that must be dispatched first.
    int fd() const;
    bool prepareRead();
    void cancelRead();
    void readEvents();
    void dispatchPending();

private:
    void bindGlobal(wl_registry* registry, uint32_t name,
        const char* interface, uint32_t version);
    void removeGlobal(uint32_t name);
    void createDevices();
    bool sendKeymap();
    uint32_t now() const;
    void pointerFrame();

    wl_display* m_display;
    wl_registry* m_registry;
    wl_seat* m_seat;
    zwlr_virtual_pointer_manager_v1* m_pointerManager;
    zwlr_virtual_pointer_v1* m_pointer;
    zwp_virtual_keyboard_manager_v1* m_keyboardManager;
    zwp_virtual_keyboard_v1* m_keyboard;
    org_kde_kwin_fake_input* m_fake;
    uint32_t m_fakeVersion;
    bool m_useWlrPointer;
    bool m_useWlrKeyboard;
    bool m_useKdePointer;
    bool m_useKdeKeyboard;
    std::vector<Output*> m_outputs;

    friend class WaylandEventQueueBuffer;
};
