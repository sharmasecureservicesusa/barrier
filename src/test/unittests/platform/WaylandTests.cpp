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

#include "platform/WaylandKeyMap.h"
#include "platform/WaylandPointerBarriers.h"
#include "platform/WaylandScreen.h"
#include "platform/WaylandSession.h"
#include "platform/IWaylandConnection.h"
#include "barrier/protocol_types.h"
#include "common/common.h"
#include "test/global/gtest.h"
#include "test/mock/barrier/MockEventQueue.h"

#include <vector>

using ::testing::NiceMock;

namespace {

class FakeConnection : public IWaylandConnection {
public:
    uint32_t caps;
    std::vector<WaylandOutputInfo> outs;
    struct Motion { double dx; double dy; };
    struct Absolute {
        int32_t x;
        int32_t y;
        int32_t originX;
        int32_t originY;
        int32_t width;
        int32_t height;
    };
    struct Button { uint32_t code; bool press; };
    struct Axis { uint32_t axis; int discrete; };
    struct Key { uint32_t code; bool press; };

    std::vector<Motion> motions;
    std::vector<Absolute> absolutes;
    std::vector<Button> buttons;
    std::vector<Axis> axes;
    std::vector<Key> keys;
    int flushes;

    FakeConnection() : caps(0), flushes(0) { }

    virtual const char* backendName() const { return "fake"; }
    virtual uint32_t capabilities() const { return caps; }
    virtual std::vector<WaylandOutputInfo> outputs() const { return outs; }
    virtual void pointerMotion(double dx, double dy) {
        Motion motion;
        motion.dx = dx;
        motion.dy = dy;
        motions.push_back(motion);
    }
    virtual void pointerMotionAbsolute(int32_t globalX, int32_t globalY,
        int32_t originX, int32_t originY, int32_t width, int32_t height) {
        Absolute absolute;
        absolute.x = globalX;
        absolute.y = globalY;
        absolute.originX = originX;
        absolute.originY = originY;
        absolute.width = width;
        absolute.height = height;
        absolutes.push_back(absolute);
    }
    virtual void pointerButton(uint32_t evdevButton, bool press) {
        Button button;
        button.code = evdevButton;
        button.press = press;
        buttons.push_back(button);
    }
    virtual void pointerAxis(uint32_t axis, int discrete) {
        Axis event;
        event.axis = axis;
        event.discrete = discrete;
        axes.push_back(event);
    }
    virtual void keyboardKey(uint32_t evdevKey, bool press) {
        Key key;
        key.code = evdevKey;
        key.press = press;
        keys.push_back(key);
    }
    virtual void flush() { ++flushes; }
    virtual IEventQueueBuffer* createEventQueueBuffer(IEventQueue*) { return NULL; }
};

WaylandOutputInfo
outputOf(int32_t x, int32_t y, int32_t width, int32_t height)
{
    WaylandOutputInfo info;
    info.x = x;
    info.y = y;
    info.width = width;
    info.height = height;
    info.scale = 1;
    info.name = "test";
    return info;
}

WaylandZone
zoneOf(uint32_t id, int32_t x, int32_t y, int32_t width, int32_t height)
{
    WaylandZone zone;
    zone.id = id;
    zone.x = x;
    zone.y = y;
    zone.width = width;
    zone.height = height;
    return zone;
}

WaylandSessionProbe
emptyProbe()
{
    WaylandSessionProbe probe;
    probe.requestedDisplay = NULL;
    probe.waylandDisplay = NULL;
    probe.x11Display = NULL;
    probe.sessionType = NULL;
    probe.backendOverride = NULL;
    probe.isPrimary = false;
    return probe;
}

} // namespace

TEST(WaylandSessionTests, displayName_recognizesWaylandAndX11)
{
    EXPECT_TRUE(waylandDisplayNameIsWayland("wayland"));
    EXPECT_TRUE(waylandDisplayNameIsWayland("wayland-0"));
    EXPECT_TRUE(waylandDisplayNameIsWayland("wayland:wayland-1"));
    EXPECT_FALSE(waylandDisplayNameIsWayland(":0"));
    EXPECT_FALSE(waylandDisplayNameIsWayland(NULL));

    EXPECT_TRUE(waylandDisplayNameIsX11(":0"));
    EXPECT_TRUE(waylandDisplayNameIsX11(":0.0"));
    EXPECT_TRUE(waylandDisplayNameIsX11("localhost:1.0"));
    EXPECT_FALSE(waylandDisplayNameIsX11("wayland-0"));
    EXPECT_FALSE(waylandDisplayNameIsX11("wayland:wayland-0"));
}

TEST(WaylandSessionTests, clientOnWaylandSession_prefersWaylandEvenWithXwayland)
{
    WaylandSessionProbe probe = emptyProbe();
    probe.waylandDisplay = "wayland-0";
    probe.x11Display = ":0";
    probe.sessionType = "wayland";
    probe.isPrimary = false;

    WaylandBackendDecision decision = waylandDecideBackend(probe);

    EXPECT_EQ(WaylandBackendChoice::UseWayland, decision.choice);
    EXPECT_FALSE(decision.forced);
}

TEST(WaylandSessionTests, serverOnWaylandSession_keepsX11ForCapture)
{
    WaylandSessionProbe probe = emptyProbe();
    probe.waylandDisplay = "wayland-0";
    probe.x11Display = ":0";
    probe.sessionType = "wayland";
    probe.isPrimary = true;

    WaylandBackendDecision decision = waylandDecideBackend(probe);

    EXPECT_EQ(WaylandBackendChoice::UseX11, decision.choice);
    EXPECT_FALSE(decision.forced);
}

TEST(WaylandSessionTests, explicitBackend_overridesSession)
{
    WaylandSessionProbe probe = emptyProbe();
    probe.waylandDisplay = "wayland-0";
    probe.x11Display = ":0";
    probe.sessionType = "wayland";
    probe.backendOverride = "x11";
    probe.isPrimary = false;
    WaylandBackendDecision decision = waylandDecideBackend(probe);
    EXPECT_EQ(WaylandBackendChoice::UseX11, decision.choice);
    EXPECT_TRUE(decision.forced);

    probe.backendOverride = "WAYLAND";
    probe.isPrimary = true;
    decision = waylandDecideBackend(probe);
    EXPECT_EQ(WaylandBackendChoice::UseWayland, decision.choice);
    EXPECT_TRUE(decision.forced);
}

TEST(WaylandSessionTests, requestedDisplay_selectsBackend)
{
    WaylandSessionProbe probe = emptyProbe();
    probe.waylandDisplay = "wayland-0";
    probe.x11Display = ":0";
    probe.sessionType = "wayland";
    probe.requestedDisplay = ":1";
    probe.isPrimary = false;
    EXPECT_EQ(WaylandBackendChoice::UseX11, waylandDecideBackend(probe).choice);

    probe.requestedDisplay = "wayland-1";
    EXPECT_EQ(WaylandBackendChoice::UseWayland, waylandDecideBackend(probe).choice);
    EXPECT_TRUE(waylandDecideBackend(probe).forced);
}

TEST(WaylandSessionTests, noDisplay_fails)
{
    WaylandSessionProbe probe = emptyProbe();
    EXPECT_EQ(WaylandBackendChoice::FailNoDisplay, waylandDecideBackend(probe).choice);

    probe.waylandDisplay = "wayland-0";
    probe.isPrimary = false;
    EXPECT_EQ(WaylandBackendChoice::UseWayland, waylandDecideBackend(probe).choice);

    probe.isPrimary = true;
    probe.waylandDisplay = NULL;
    probe.x11Display = ":0";
    EXPECT_EQ(WaylandBackendChoice::UseX11, waylandDecideBackend(probe).choice);
}

TEST(WaylandKeyMapTests, lettersAndSpecials_mapToEvdev)
{
    EXPECT_EQ(kWaylandKeyA, waylandEvdevKeycode('a'));
    EXPECT_EQ(kWaylandKeyA, waylandEvdevKeycode('A'));
    EXPECT_EQ(kWaylandKeyEnter, waylandEvdevKeycode(kKeyReturn));
    EXPECT_EQ(kWaylandKeyLeft, waylandEvdevKeycode(kKeyLeft));
    EXPECT_EQ(kWaylandKeyLeftShift, waylandEvdevKeycode(kKeyShift_L));
    EXPECT_EQ(static_cast<uint16_t>(0), waylandEvdevKeycode(kKeyNone));
    EXPECT_EQ(38u, waylandXkbKeycode('a'));
    EXPECT_EQ(kWaylandBtnLeft, waylandEvdevButton(kButtonLeft));
    EXPECT_EQ(kWaylandBtnRight, waylandEvdevButton(kButtonRight));
    EXPECT_EQ(kWaylandBtnMiddle, waylandEvdevButton(kButtonMiddle));
    EXPECT_EQ(0u, waylandEvdevButton(kButtonNone));
}

TEST(WaylandKeyMapTests, consumeNotches_accumulatesPartialDetents)
{
    int accumulated = 0;
    EXPECT_EQ(0, waylandConsumeNotches(accumulated, 60, 120));
    EXPECT_EQ(1, waylandConsumeNotches(accumulated, 60, 120));
    EXPECT_EQ(0, accumulated);
    EXPECT_EQ(-1, waylandConsumeNotches(accumulated, -120, 120));
}

TEST(WaylandPointerBarrierTests, singleScreen_emitsEachActiveEdge)
{
    std::vector<WaylandZone> zones;
    zones.push_back(zoneOf(1, 0, 0, 1920, 1080));

    std::vector<WaylandPointerBarrier> barriers =
        waylandPointerBarriersForSides(zones, kLeftMask | kRightMask | kTopMask | kBottomMask);

    ASSERT_EQ(4u, barriers.size());
    EXPECT_EQ(kLeft, barriers[0].side);
    EXPECT_EQ(0, barriers[0].x1);
    EXPECT_EQ(0, barriers[0].y1);
    EXPECT_EQ(0, barriers[0].x2);
    EXPECT_EQ(1080, barriers[0].y2);

    EXPECT_EQ(kRight, barriers[1].side);
    EXPECT_EQ(1920, barriers[1].x1);
    EXPECT_EQ(1080, barriers[1].y2);

    EXPECT_EQ(kTop, barriers[2].side);
    EXPECT_EQ(0, barriers[2].y1);
    EXPECT_EQ(1920, barriers[2].x2);

    EXPECT_EQ(kBottom, barriers[3].side);
    EXPECT_EQ(1080, barriers[3].y1);
    EXPECT_EQ(1920, barriers[3].x2);
}

TEST(WaylandPointerBarrierTests, sideBySide_omitsTheSharedEdge)
{
    std::vector<WaylandZone> zones;
    zones.push_back(zoneOf(1, 0, 0, 1920, 1080));
    zones.push_back(zoneOf(2, 1920, 0, 1920, 1080));

    std::vector<WaylandPointerBarrier> right =
        waylandPointerBarriersForSides(zones, kRightMask);
    ASSERT_EQ(1u, right.size());
    EXPECT_EQ(2u, right[0].zoneId);
    EXPECT_EQ(3840, right[0].x1);
    EXPECT_EQ(0, right[0].y1);
    EXPECT_EQ(1080, right[0].y2);

    std::vector<WaylandPointerBarrier> left =
        waylandPointerBarriersForSides(zones, kLeftMask);
    ASSERT_EQ(1u, left.size());
    EXPECT_EQ(1u, left[0].zoneId);
    EXPECT_EQ(0, left[0].x1);
}

TEST(WaylandPointerBarrierTests, partialOverlap_splitsTheOuterSegment)
{
    std::vector<WaylandZone> zones;
    zones.push_back(zoneOf(1, 0, 0, 100, 100));
    zones.push_back(zoneOf(2, 100, 50, 100, 100));

    std::vector<WaylandPointerBarrier> left =
        waylandPointerBarriersForSides(zones, kLeftMask);

    ASSERT_EQ(2u, left.size());
    EXPECT_EQ(1u, left[0].zoneId);
    EXPECT_EQ(0, left[0].y1);
    EXPECT_EQ(100, left[0].y2);
    EXPECT_EQ(2u, left[1].zoneId);
    EXPECT_EQ(100, left[1].x1);
    EXPECT_EQ(100, left[1].y1);
    EXPECT_EQ(150, left[1].y2);
}

TEST(WaylandScreenTests, shapeAndAbsoluteMove_useOutputs)
{
    NiceMock<MockEventQueue> events;
    FakeConnection connection;
    connection.caps = kWaylandCapPointerAbsolute | kWaylandCapPointerRelative |
        kWaylandCapPointerButton | kWaylandCapPointerAxis | kWaylandCapKeyboard;
    connection.outs.push_back(outputOf(0, 0, 800, 600));
    WaylandScreen screen(false, 120, &events, &connection, false);

    SInt32 x = 0, y = 0, w = 0, h = 0;
    screen.getShape(x, y, w, h);
    EXPECT_EQ(0, x);
    EXPECT_EQ(0, y);
    EXPECT_EQ(800, w);
    EXPECT_EQ(600, h);

    screen.fakeMouseMove(10, 20);
    ASSERT_EQ(1u, connection.absolutes.size());
    EXPECT_EQ(10, connection.absolutes[0].x);
    EXPECT_EQ(20, connection.absolutes[0].y);
    EXPECT_EQ(800, connection.absolutes[0].width);
    EXPECT_EQ(600, connection.absolutes[0].height);
}

TEST(WaylandScreenTests, relativeMove_whenAbsoluteIsMissing)
{
    NiceMock<MockEventQueue> events;
    FakeConnection connection;
    connection.caps = kWaylandCapPointerRelative;
    connection.outs.push_back(outputOf(0, 0, 800, 600));
    WaylandScreen screen(false, 120, &events, &connection, false);

    screen.fakeMouseMove(410, 300);
    ASSERT_EQ(1u, connection.motions.size());
    EXPECT_DOUBLE_EQ(10.0, connection.motions[0].dx);
    EXPECT_DOUBLE_EQ(0.0, connection.motions[0].dy);
    EXPECT_TRUE(connection.absolutes.empty());
}

TEST(WaylandScreenTests, wheel_positiveBarrierDeltaScrollsUp)
{
    NiceMock<MockEventQueue> events;
    FakeConnection connection;
    connection.caps = kWaylandCapPointerAxis;
    connection.outs.push_back(outputOf(0, 0, 800, 600));
    WaylandScreen screen(false, 120, &events, &connection, false);

    screen.fakeMouseWheel(0, 60);
    EXPECT_TRUE(connection.axes.empty());
    screen.fakeMouseWheel(0, 60);
    ASSERT_EQ(1u, connection.axes.size());
    EXPECT_EQ(kWaylandAxisVertical, connection.axes[0].axis);
    EXPECT_EQ(-1, connection.axes[0].discrete);

    screen.fakeMouseWheel(120, 0);
    ASSERT_EQ(2u, connection.axes.size());
    EXPECT_EQ(kWaylandAxisHorizontal, connection.axes[1].axis);
    EXPECT_EQ(1, connection.axes[1].discrete);
}

TEST(WaylandScreenTests, buttonAndKey_useEvdevCodes)
{
    NiceMock<MockEventQueue> events;
    FakeConnection connection;
    connection.caps = kWaylandCapPointerButton | kWaylandCapKeyboard;
    connection.outs.push_back(outputOf(0, 0, 800, 600));
    WaylandScreen screen(false, 120, &events, &connection, false);

    screen.fakeMouseButton(kButtonLeft, true);
    ASSERT_EQ(1u, connection.buttons.size());
    EXPECT_EQ(kWaylandBtnLeft, connection.buttons[0].code);
    EXPECT_TRUE(connection.buttons[0].press);
    UInt32 button = 0;
    EXPECT_TRUE(screen.isAnyMouseButtonDown(button));
    EXPECT_EQ(kButtonLeft, button);

    screen.fakeKeyDown('a', 0, 1);
    ASSERT_FALSE(connection.keys.empty());
    EXPECT_EQ(kWaylandKeyA, connection.keys[0].code);
    EXPECT_TRUE(connection.keys[0].press);

    const size_t beforeUp = connection.keys.size();
    EXPECT_TRUE(screen.fakeKeyUp(1));
    ASSERT_GT(connection.keys.size(), beforeUp);
    EXPECT_FALSE(connection.keys.back().press);
    EXPECT_EQ(kWaylandKeyA, connection.keys.back().code);
}

TEST(WaylandScreenTests, reconfigure_storesOuterBarriers)
{
    NiceMock<MockEventQueue> events;
    FakeConnection connection;
    connection.outs.push_back(outputOf(0, 0, 1920, 1080));
    connection.outs.push_back(outputOf(1920, 0, 1920, 1080));
    WaylandScreen screen(true, 120, &events, &connection, false);

    screen.reconfigure(kRightMask);
    const std::vector<WaylandPointerBarrier>& barriers = screen.pointerBarriers();
    ASSERT_EQ(1u, barriers.size());
    EXPECT_EQ(3840, barriers[0].x1);
    EXPECT_FALSE(screen.leave());
}

#if HAVE_WAYLAND

#include "platform/WaylandClient.h"
#include "wlr-virtual-pointer-unstable-v1-server.h"
#include "virtual-keyboard-unstable-v1-server.h"

#include <wayland-server.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>

namespace {

struct ProtocolRecorder {
    std::mutex mu;
    int motions;
    double dx;
    double dy;
    int absolutes;
    uint32_t ax;
    uint32_t ay;
    uint32_t axExtent;
    uint32_t ayExtent;
    int buttons;
    uint32_t button;
    uint32_t buttonState;
    int keys;
    uint32_t key;
    uint32_t keyState;
    int keymaps;
    std::string keymap;

    ProtocolRecorder() :
        motions(0), dx(0), dy(0), absolutes(0), ax(0), ay(0),
        axExtent(0), ayExtent(0), buttons(0), button(0), buttonState(0),
        keys(0), key(0), keyState(0), keymaps(0) { }
};

void
recordMotion(struct wl_client*, struct wl_resource* resource, uint32_t,
    wl_fixed_t dx, wl_fixed_t dy)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    std::lock_guard<std::mutex> lock(recorder->mu);
    recorder->motions += 1;
    recorder->dx = wl_fixed_to_double(dx);
    recorder->dy = wl_fixed_to_double(dy);
}

void
recordAbsolute(struct wl_client*, struct wl_resource* resource, uint32_t,
    uint32_t x, uint32_t y, uint32_t xExtent, uint32_t yExtent)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    std::lock_guard<std::mutex> lock(recorder->mu);
    recorder->absolutes += 1;
    recorder->ax = x;
    recorder->ay = y;
    recorder->axExtent = xExtent;
    recorder->ayExtent = yExtent;
}

void
recordButton(struct wl_client*, struct wl_resource* resource, uint32_t,
    uint32_t button, uint32_t state)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    std::lock_guard<std::mutex> lock(recorder->mu);
    recorder->buttons += 1;
    recorder->button = button;
    recorder->buttonState = state;
}

void
ignoreAxis(struct wl_client*, struct wl_resource*, uint32_t, uint32_t, wl_fixed_t) { }
void
ignoreFrame(struct wl_client*, struct wl_resource*) { }
void
ignoreAxisSource(struct wl_client*, struct wl_resource*, uint32_t) { }
void
ignoreAxisStop(struct wl_client*, struct wl_resource*, uint32_t, uint32_t) { }
void
ignoreAxisDiscrete(struct wl_client*, struct wl_resource*, uint32_t, uint32_t, wl_fixed_t, int32_t) { }
void
ignoreDestroy(struct wl_client*, struct wl_resource*) { }

const struct zwlr_virtual_pointer_v1_interface kPointerImpl = {
    recordMotion,
    recordAbsolute,
    recordButton,
    ignoreAxis,
    ignoreFrame,
    ignoreAxisSource,
    ignoreAxisStop,
    ignoreAxisDiscrete,
    ignoreDestroy
};

void
createPointer(struct wl_client* client, struct wl_resource* resource,
    struct wl_resource*, uint32_t id)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    struct wl_resource* pointer = wl_resource_create(client,
        &zwlr_virtual_pointer_v1_interface, wl_resource_get_version(resource), id);
    wl_resource_set_implementation(pointer, &kPointerImpl, recorder, NULL);
}

const struct zwlr_virtual_pointer_manager_v1_interface kPointerManagerImpl = {
    createPointer,
    ignoreDestroy,
    NULL
};

void
recordKeymap(struct wl_client*, struct wl_resource* resource, uint32_t,
    int32_t fd, uint32_t size)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    std::string text;
    if (fd >= 0 && size > 0 && size < 100000u) {
        text.resize(size);
        ssize_t n = pread(fd, &text[0], size, 0);
        if (n > 0) {
            text.resize(static_cast<size_t>(n));
        }
        else {
            text.clear();
        }
    }
    if (fd >= 0) {
        close(fd);
    }
    std::lock_guard<std::mutex> lock(recorder->mu);
    recorder->keymaps += 1;
    recorder->keymap = text;
}

void
recordKey(struct wl_client*, struct wl_resource* resource, uint32_t,
    uint32_t key, uint32_t state)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    std::lock_guard<std::mutex> lock(recorder->mu);
    recorder->keys += 1;
    recorder->key = key;
    recorder->keyState = state;
}

void
ignoreModifiers(struct wl_client*, struct wl_resource*, uint32_t, uint32_t, uint32_t, uint32_t) { }

const struct zwp_virtual_keyboard_v1_interface kKeyboardImpl = {
    recordKeymap,
    recordKey,
    ignoreModifiers,
    ignoreDestroy
};

void
createKeyboard(struct wl_client* client, struct wl_resource* resource,
    struct wl_resource*, uint32_t id)
{
    ProtocolRecorder* recorder = static_cast<ProtocolRecorder*>(
        wl_resource_get_user_data(resource));
    struct wl_resource* keyboard = wl_resource_create(client,
        &zwp_virtual_keyboard_v1_interface, 1, id);
    wl_resource_set_implementation(keyboard, &kKeyboardImpl, recorder, NULL);
}

const struct zwp_virtual_keyboard_manager_v1_interface kKeyboardManagerImpl = {
    createKeyboard
};

void
bindPointerManager(struct wl_client* client, void* data, uint32_t version, uint32_t id)
{
    struct wl_resource* resource = wl_resource_create(client,
        &zwlr_virtual_pointer_manager_v1_interface, version, id);
    wl_resource_set_implementation(resource, &kPointerManagerImpl, data, NULL);
}

void
bindKeyboardManager(struct wl_client* client, void* data, uint32_t version, uint32_t id)
{
    struct wl_resource* resource = wl_resource_create(client,
        &zwp_virtual_keyboard_manager_v1_interface, version, id);
    wl_resource_set_implementation(resource, &kKeyboardManagerImpl, data, NULL);
}

const struct wl_seat_interface kSeatImpl = { NULL, NULL, NULL, NULL };

void
bindSeat(struct wl_client* client, void* data, uint32_t version, uint32_t id)
{
    uint32_t bound = version < 5 ? version : 5;
    struct wl_resource* resource = wl_resource_create(client, &wl_seat_interface, bound, id);
    wl_resource_set_implementation(resource, &kSeatImpl, data, NULL);
}

const struct wl_output_interface kOutputImpl = { NULL };

void
bindOutput(struct wl_client* client, void* data, uint32_t version, uint32_t id)
{
    uint32_t bound = version < 3 ? version : 3;
    struct wl_resource* resource = wl_resource_create(client, &wl_output_interface, bound, id);
    wl_resource_set_implementation(resource, &kOutputImpl, data, NULL);
    wl_output_send_geometry(resource, 0, 0, 0, 0, 0, "Barrier", "Test", 0);
    wl_output_send_mode(resource, WL_OUTPUT_MODE_CURRENT, 1920, 1080, 60000);
    if (bound >= 2) {
        wl_output_send_done(resource);
    }
}

class TestCompositor {
public:
    TestCompositor() : m_display(NULL), m_stop(false), m_hadRuntime(false) { }

    ~TestCompositor()
    {
        stop();
    }

    bool start(const std::string& runtimeDir, const std::string& socket)
    {
        if (mkdir(runtimeDir.c_str(), 0700) != 0 && errno != EEXIST) {
            return false;
        }
        m_oldRuntime = getenv("XDG_RUNTIME_DIR") != NULL ? getenv("XDG_RUNTIME_DIR") : "";
        m_hadRuntime = getenv("XDG_RUNTIME_DIR") != NULL;
        setenv("XDG_RUNTIME_DIR", runtimeDir.c_str(), 1);

        m_display = wl_display_create();
        if (m_display == NULL) {
            return false;
        }
        if (wl_display_add_socket(m_display, socket.c_str()) != 0) {
            wl_display_destroy(m_display);
            m_display = NULL;
            return false;
        }
        wl_global_create(m_display, &wl_output_interface, 3, &m_recorder, bindOutput);
        wl_global_create(m_display, &wl_seat_interface, 5, &m_recorder, bindSeat);
        wl_global_create(m_display, &zwlr_virtual_pointer_manager_v1_interface, 2,
            &m_recorder, bindPointerManager);
        wl_global_create(m_display, &zwp_virtual_keyboard_manager_v1_interface, 1,
            &m_recorder, bindKeyboardManager);
        m_thread = std::thread(&TestCompositor::run, this);
        return true;
    }

    void stop()
    {
        m_stop.store(true);
        if (m_thread.joinable()) {
            m_thread.join();
        }
        if (m_display != NULL) {
            wl_display_destroy(m_display);
            m_display = NULL;
        }
        if (m_hadRuntime) {
            setenv("XDG_RUNTIME_DIR", m_oldRuntime.c_str(), 1);
        }
        else {
            unsetenv("XDG_RUNTIME_DIR");
        }
        m_hadRuntime = false;
    }

    ProtocolRecorder& recorder() { return m_recorder; }

private:
    void run()
    {
        struct wl_event_loop* loop = wl_display_get_event_loop(m_display);
        while (!m_stop.load()) {
            wl_event_loop_dispatch(loop, 50);
            wl_display_flush_clients(m_display);
        }
    }

    wl_display* m_display;
    std::atomic<bool> m_stop;
    std::thread m_thread;
    ProtocolRecorder m_recorder;
    std::string m_oldRuntime;
    bool m_hadRuntime;
};

template <typename Predicate>
bool
waitUntil(Predicate predicate)
{
    for (int i = 0; i < 50; ++i) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

} // namespace

TEST(WaylandClientTests, injectsPointerAndKeyboardIntoARealSocket)
{
    const std::string runtime = std::string("/tmp/barrier-wl-") + std::to_string(getpid());
    const std::string socket = "bwl" + std::to_string(getpid());
    TestCompositor compositor;
    ASSERT_TRUE(compositor.start(runtime, socket));

    WaylandClient client;
    ASSERT_TRUE(client.connect(socket.c_str())) << "compositor socket " << socket;
    std::vector<WaylandOutputInfo> outputs = client.outputs();
    ASSERT_EQ(1u, outputs.size());
    EXPECT_EQ(1920, outputs[0].width);
    EXPECT_EQ(1080, outputs[0].height);
    EXPECT_NE(std::string::npos, client.backendName()
        ? std::string(client.backendName()).find("wlroots")
        : std::string::npos);

    client.pointerMotion(12.5, -3.0);
    client.pointerMotionAbsolute(10, 20, 0, 0, 1920, 1080);
    client.pointerButton(kWaylandBtnLeft, true);
    client.keyboardKey(kWaylandKeyA, true);
    client.flush();

    ProtocolRecorder& recorder = compositor.recorder();
    ASSERT_TRUE(waitUntil([&recorder]() {
        std::lock_guard<std::mutex> lock(recorder.mu);
        return recorder.motions >= 1 && recorder.absolutes >= 1 &&
            recorder.buttons >= 1 && recorder.keys >= 1;
    }));

    {
        std::lock_guard<std::mutex> lock(recorder.mu);
        EXPECT_DOUBLE_EQ(12.5, recorder.dx);
        EXPECT_DOUBLE_EQ(-3.0, recorder.dy);
        EXPECT_EQ(10u, recorder.ax);
        EXPECT_EQ(20u, recorder.ay);
        EXPECT_EQ(1920u, recorder.axExtent);
        EXPECT_EQ(1080u, recorder.ayExtent);
        EXPECT_EQ(kWaylandBtnLeft, recorder.button);
        EXPECT_EQ(1u, recorder.buttonState);
        EXPECT_EQ(kWaylandKeyA + 8u, recorder.key);
        EXPECT_EQ(1u, recorder.keyState);
        EXPECT_GE(recorder.keymaps, 1);
        EXPECT_NE(std::string::npos, recorder.keymap.find("xkb_keymap"));
    }

    client.disconnect();
    compositor.stop();
}

#endif
