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

#include "platform/WaylandClient.h"

#include "platform/WaylandEventQueueBuffer.h"
#include "base/Log.h"

#include "wlr-virtual-pointer-unstable-v1-client.h"
#include "virtual-keyboard-unstable-v1-client.h"
#include "fake-input-client.h"

#include <wayland-client.h>

#include <cerrno>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <poll.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace {

const char kEvdevKeymap[] =
    "xkb_keymap {\n"
    "xkb_keycodes { include \"evdev+aliases(qwerty)\" };\n"
    "xkb_types { include \"complete\" };\n"
    "xkb_compat { include \"complete\" };\n"
    "xkb_symbols { include \"pc+us+inet(evdev)\" };\n"
    "xkb_geometry { include \"pc(pc105)\" };\n"
    "};\n";

const wl_registry_listener kRegistryListener = {
    WaylandClient::onGlobal,
    WaylandClient::onGlobalRemove
};

void
outputGeometry(void* data, wl_output*, int32_t x, int32_t y, int32_t,
    int32_t, int32_t, const char*, const char*, int32_t)
{
    WaylandClient::Output* output = static_cast<WaylandClient::Output*>(data);
    output->x = x;
    output->y = y;
}

void
outputMode(void* data, wl_output*, uint32_t flags, int32_t width,
    int32_t height, int32_t)
{
    if ((flags & WL_OUTPUT_MODE_CURRENT) == 0) {
        return;
    }
    WaylandClient::Output* output = static_cast<WaylandClient::Output*>(data);
    output->width = width;
    output->height = height;
}

void
outputDone(void*, wl_output*)
{
}

void
outputScale(void* data, wl_output*, int32_t factor)
{
    WaylandClient::Output* output = static_cast<WaylandClient::Output*>(data);
    output->scale = factor > 0 ? factor : 1;
}

void
outputName(void* data, wl_output*, const char* name)
{
    WaylandClient::Output* output = static_cast<WaylandClient::Output*>(data);
    output->name = name != NULL ? name : "";
}

void
outputDescription(void*, wl_output*, const char*)
{
}

const wl_output_listener kOutputListener = {
    outputGeometry,
    outputMode,
    outputDone,
    outputScale,
    outputName,
    outputDescription
};

const char*
socketName(const char* displayName, std::string& storage)
{
    if (displayName == NULL || displayName[0] == '\0' ||
        std::strcmp(displayName, "wayland") == 0) {
        return NULL;
    }
    if (std::strncmp(displayName, "wayland:", 8) == 0) {
        storage.assign(displayName + 8);
        return storage.c_str();
    }
    return displayName;
}

uint32_t
clampLocal(int32_t value, int32_t extent)
{
    if (value < 0) {
        return 0;
    }
    if (extent > 0 && value > extent) {
        return static_cast<uint32_t>(extent);
    }
    return static_cast<uint32_t>(value);
}

} // namespace

WaylandClient::WaylandClient() :
    m_display(NULL),
    m_registry(NULL),
    m_seat(NULL),
    m_pointerManager(NULL),
    m_pointer(NULL),
    m_keyboardManager(NULL),
    m_keyboard(NULL),
    m_fake(NULL),
    m_fakeVersion(0),
    m_useWlrPointer(false),
    m_useWlrKeyboard(false),
    m_useKdePointer(false),
    m_useKdeKeyboard(false)
{
}

WaylandClient::~WaylandClient()
{
    disconnect();
}

bool
WaylandClient::connect(const char* displayName)
{
    disconnect();
    std::string storage;
    const char* name = socketName(displayName, storage);
    m_display = wl_display_connect(name);
    if (m_display == NULL) {
        LOG((CLOG_DEBUG "wl_display_connect(%s) failed",
            name == NULL ? "default" : name));
        return false;
    }
    m_registry = wl_display_get_registry(m_display);
    wl_registry_add_listener(m_registry, &kRegistryListener, this);
    if (wl_display_roundtrip(m_display) < 0) {
        disconnect();
        return false;
    }
    createDevices();
    if (wl_display_roundtrip(m_display) < 0) {
        disconnect();
        return false;
    }
    LOG((CLOG_DEBUG "wayland devices: wlr-pointer=%d wlr-keyboard=%d kde-pointer=%d kde-keyboard=%d outputs=%d",
        m_useWlrPointer ? 1 : 0,
        m_useWlrKeyboard ? 1 : 0,
        m_useKdePointer ? 1 : 0,
        m_useKdeKeyboard ? 1 : 0,
        static_cast<int>(m_outputs.size())));
    return true;
}

void
WaylandClient::disconnect()
{
    // wl_display_disconnect frees every proxy. Do not destroy them first.
    if (m_display != NULL) {
        wl_display_disconnect(m_display);
    }
    m_display = NULL;
    m_registry = NULL;
    m_seat = NULL;
    m_pointerManager = NULL;
    m_pointer = NULL;
    m_keyboardManager = NULL;
    m_keyboard = NULL;
    m_fake = NULL;
    m_fakeVersion = 0;
    m_useWlrPointer = false;
    m_useWlrKeyboard = false;
    m_useKdePointer = false;
    m_useKdeKeyboard = false;
    for (size_t i = 0; i < m_outputs.size(); ++i) {
        delete m_outputs[i];
    }
    m_outputs.clear();
}

const char*
WaylandClient::backendName() const
{
    if (m_useWlrPointer && m_useWlrKeyboard) {
        return "wlroots virtual pointer and keyboard";
    }
    if (m_useWlrPointer && m_useKdeKeyboard) {
        return "wlroots virtual pointer and KDE fake input keyboard";
    }
    if (m_useKdePointer && m_useKdeKeyboard) {
        return "KDE KWin fake input";
    }
    if (m_useWlrPointer) {
        return "wlroots virtual pointer";
    }
    if (m_useKdePointer) {
        return "KDE KWin fake input pointer";
    }
    if (m_useWlrKeyboard || m_useKdeKeyboard) {
        return "wayland virtual keyboard";
    }
    return "wayland (no injection protocol)";
}

uint32_t
WaylandClient::capabilities() const
{
    uint32_t caps = 0;
    if (m_useWlrPointer || m_useKdePointer) {
        caps |= kWaylandCapPointerRelative;
        caps |= kWaylandCapPointerButton;
        caps |= kWaylandCapPointerAxis;
    }
    if (m_useWlrPointer || (m_useKdePointer && m_fakeVersion >= 3)) {
        caps |= kWaylandCapPointerAbsolute;
    }
    if (m_useWlrKeyboard || m_useKdeKeyboard) {
        caps |= kWaylandCapKeyboard;
    }
    return caps;
}

std::vector<WaylandOutputInfo>
WaylandClient::outputs() const
{
    std::vector<WaylandOutputInfo> result;
    for (size_t i = 0; i < m_outputs.size(); ++i) {
        const Output* output = m_outputs[i];
        if (output->width <= 0 || output->height <= 0) {
            continue;
        }
        int32_t scale = output->scale > 0 ? output->scale : 1;
        WaylandOutputInfo info;
        info.x = output->x;
        info.y = output->y;
        info.width = output->width / scale;
        info.height = output->height / scale;
        info.scale = scale;
        info.name = output->name;
        if (info.width <= 0 || info.height <= 0) {
            continue;
        }
        result.push_back(info);
    }
    return result;
}

void
WaylandClient::pointerMotion(double dx, double dy)
{
    if (m_useWlrPointer) {
        zwlr_virtual_pointer_v1_motion(m_pointer, now(),
            wl_fixed_from_double(dx), wl_fixed_from_double(dy));
        pointerFrame();
    }
    else if (m_useKdePointer) {
        org_kde_kwin_fake_input_pointer_motion(m_fake,
            wl_fixed_from_double(dx), wl_fixed_from_double(dy));
    }
}

void
WaylandClient::pointerMotionAbsolute(int32_t globalX, int32_t globalY,
    int32_t originX, int32_t originY, int32_t width, int32_t height)
{
    if (m_useWlrPointer) {
        uint32_t x = clampLocal(globalX - originX, width);
        uint32_t y = clampLocal(globalY - originY, height);
        uint32_t extentX = width > 0 ? static_cast<uint32_t>(width) : 1u;
        uint32_t extentY = height > 0 ? static_cast<uint32_t>(height) : 1u;
        zwlr_virtual_pointer_v1_motion_absolute(
            m_pointer, now(), x, y, extentX, extentY);
        pointerFrame();
    }
    else if (m_useKdePointer && m_fakeVersion >= 3) {
        org_kde_kwin_fake_input_pointer_motion_absolute(m_fake,
            wl_fixed_from_double(static_cast<double>(globalX)),
            wl_fixed_from_double(static_cast<double>(globalY)));
    }
}

void
WaylandClient::pointerButton(uint32_t evdevButton, bool press)
{
    uint32_t state = press ? WL_POINTER_BUTTON_STATE_PRESSED
                           : WL_POINTER_BUTTON_STATE_RELEASED;
    if (m_useWlrPointer) {
        zwlr_virtual_pointer_v1_button(m_pointer, now(), evdevButton, state);
        pointerFrame();
    }
    else if (m_useKdePointer) {
        org_kde_kwin_fake_input_button(m_fake, evdevButton, state);
    }
}

void
WaylandClient::pointerAxis(uint32_t axis, int discrete)
{
    if (discrete == 0) {
        return;
    }
    if (m_useWlrPointer) {
        // A wheel click is 10 pointer-axis units, matching wl_pointer clients.
        wl_fixed_t value = wl_fixed_from_double(static_cast<double>(discrete) * 10.0);
        if (zwlr_virtual_pointer_v1_get_version(m_pointer) >= 2) {
            zwlr_virtual_pointer_v1_axis_source(
                m_pointer, WL_POINTER_AXIS_SOURCE_WHEEL);
        }
        zwlr_virtual_pointer_v1_axis(m_pointer, now(), axis, value);
        if (zwlr_virtual_pointer_v1_get_version(m_pointer) >= 2) {
            zwlr_virtual_pointer_v1_axis_discrete(
                m_pointer, now(), axis, value, discrete);
        }
        pointerFrame();
    }
    else if (m_useKdePointer) {
        // KWin treats the fake-input axis value as libinput wheel degrees.
        wl_fixed_t value = wl_fixed_from_double(static_cast<double>(discrete) * 15.0);
        org_kde_kwin_fake_input_axis(m_fake, axis, value);
    }
}

void
WaylandClient::keyboardKey(uint32_t evdevKey, bool press)
{
    uint32_t state = press ? WL_KEYBOARD_KEY_STATE_PRESSED
                           : WL_KEYBOARD_KEY_STATE_RELEASED;
    if (m_useWlrKeyboard) {
        // evdev keymaps number XKB keycodes as linux code + 8.
        zwp_virtual_keyboard_v1_key(
            m_keyboard, now(), evdevKey + 8u, state);
    }
    else if (m_useKdeKeyboard) {
        org_kde_kwin_fake_input_keyboard_key(m_fake, evdevKey, state);
    }
}

void
WaylandClient::flush()
{
    if (m_display == NULL) {
        return;
    }
    while (wl_display_flush(m_display) < 0) {
        if (errno != EAGAIN) {
            LOG((CLOG_WARN "wayland flush failed: %s", std::strerror(errno)));
            return;
        }
        pollfd pfd;
        pfd.fd = wl_display_get_fd(m_display);
        pfd.events = POLLOUT;
        pfd.revents = 0;
        if (poll(&pfd, 1, 50) <= 0) {
            return;
        }
    }
}

IEventQueueBuffer*
WaylandClient::createEventQueueBuffer(IEventQueue* events)
{
    if (fd() < 0) {
        return NULL;
    }
    return new WaylandEventQueueBuffer(this, events);
}

int
WaylandClient::fd() const
{
    if (m_display == NULL) {
        return -1;
    }
    return wl_display_get_fd(m_display);
}

bool
WaylandClient::prepareRead()
{
    return m_display != NULL && wl_display_prepare_read(m_display) == 0;
}

void
WaylandClient::cancelRead()
{
    if (m_display != NULL) {
        wl_display_cancel_read(m_display);
    }
}

void
WaylandClient::readEvents()
{
    if (m_display != NULL) {
        wl_display_read_events(m_display);
    }
}

void
WaylandClient::dispatchPending()
{
    if (m_display != NULL) {
        wl_display_dispatch_pending(m_display);
    }
}

void
WaylandClient::bindGlobal(wl_registry* registry, uint32_t name,
    const char* interface, uint32_t version)
{
    if (std::strcmp(interface, "wl_seat") == 0 && m_seat == NULL) {
        uint32_t bindVersion = std::min(version, 5u);
        m_seat = static_cast<wl_seat*>(wl_registry_bind(
            registry, name, &wl_seat_interface, bindVersion));
    }
    else if (std::strcmp(interface, "wl_output") == 0) {
        uint32_t bindVersion = std::min(version, 4u);
        wl_output* output = static_cast<wl_output*>(wl_registry_bind(
            registry, name, &wl_output_interface, bindVersion));
        Output* state = new Output();
        state->globalName = name;
        state->output = output;
        state->x = 0;
        state->y = 0;
        state->width = 0;
        state->height = 0;
        state->scale = 1;
        wl_output_add_listener(output, &kOutputListener, state);
        m_outputs.push_back(state);
    }
    else if (std::strcmp(interface, "zwlr_virtual_pointer_manager_v1") == 0 &&
            m_pointerManager == NULL) {
        uint32_t bindVersion = std::min(version, 2u);
        m_pointerManager = static_cast<zwlr_virtual_pointer_manager_v1*>(
            wl_registry_bind(registry, name,
                &zwlr_virtual_pointer_manager_v1_interface, bindVersion));
    }
    else if (std::strcmp(interface, "zwp_virtual_keyboard_manager_v1") == 0 &&
            m_keyboardManager == NULL) {
        m_keyboardManager = static_cast<zwp_virtual_keyboard_manager_v1*>(
            wl_registry_bind(registry, name,
                &zwp_virtual_keyboard_manager_v1_interface, 1));
    }
    else if (std::strcmp(interface, "org_kde_kwin_fake_input") == 0 &&
            m_fake == NULL) {
        m_fakeVersion = std::min(version, 6u);
        m_fake = static_cast<org_kde_kwin_fake_input*>(wl_registry_bind(
            registry, name, &org_kde_kwin_fake_input_interface, m_fakeVersion));
    }
}

void
WaylandClient::removeGlobal(uint32_t name)
{
    for (std::vector<Output*>::iterator i = m_outputs.begin();
            i != m_outputs.end(); ++i) {
        if ((*i)->globalName == name) {
            if ((*i)->output != NULL && m_display != NULL) {
                wl_output_destroy((*i)->output);
            }
            delete *i;
            m_outputs.erase(i);
            return;
        }
    }
}

void
WaylandClient::createDevices()
{
    if (m_pointerManager != NULL) {
        m_pointer = zwlr_virtual_pointer_manager_v1_create_virtual_pointer(
            m_pointerManager, m_seat);
        m_useWlrPointer = m_pointer != NULL;
    }
    if (m_keyboardManager != NULL && m_seat != NULL) {
        m_keyboard = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(
            m_keyboardManager, m_seat);
        m_useWlrKeyboard = m_keyboard != NULL && sendKeymap();
        if (m_keyboard != NULL && !m_useWlrKeyboard) {
            LOG((CLOG_WARN "failed to install the Wayland virtual keyboard keymap"));
        }
    }
    else if (m_keyboardManager != NULL && m_seat == NULL) {
        LOG((CLOG_WARN "wayland compositor advertised a virtual keyboard but no seat"));
    }
    if (m_fake != NULL) {
        org_kde_kwin_fake_input_authenticate(m_fake, "Barrier",
            "Inject keyboard and pointer events for Barrier");
    }
    m_useKdePointer = m_fake != NULL && !m_useWlrPointer;
    m_useKdeKeyboard = m_fake != NULL && m_fakeVersion >= 4 && !m_useWlrKeyboard;
}

bool
WaylandClient::sendKeymap()
{
    if (m_keyboard == NULL) {
        return false;
    }
    // MFD_CLOEXEC is 1. syscall avoids requiring _GNU_SOURCE for memfd_create.
    int fd = static_cast<int>(syscall(SYS_memfd_create, "barrier-keymap", 1));
    if (fd < 0) {
        return false;
    }
    const size_t size = std::strlen(kEvdevKeymap);
    const ssize_t wrote = ::write(fd, kEvdevKeymap, size);
    if (wrote < 0 || static_cast<size_t>(wrote) != size) {
        ::close(fd);
        return false;
    }
    zwp_virtual_keyboard_v1_keymap(m_keyboard, 1, fd, static_cast<uint32_t>(size));
    // Flush before closing so libwayland still has the fd when it sends it.
    flush();
    ::close(fd);
    return true;
}

uint32_t
WaylandClient::now() const
{
    timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return static_cast<uint32_t>(
        static_cast<uint64_t>(ts.tv_sec) * 1000u +
        static_cast<uint64_t>(ts.tv_nsec) / 1000000u);
}

void
WaylandClient::pointerFrame()
{
    if (m_pointer != NULL) {
        zwlr_virtual_pointer_v1_frame(m_pointer);
    }
}

void
WaylandClient::onGlobal(void* data, wl_registry* registry, uint32_t name,
    const char* interface, uint32_t version)
{
    static_cast<WaylandClient*>(data)->bindGlobal(registry, name, interface, version);
}

void
WaylandClient::onGlobalRemove(void* data, wl_registry*, uint32_t name)
{
    static_cast<WaylandClient*>(data)->removeGlobal(name);
}
