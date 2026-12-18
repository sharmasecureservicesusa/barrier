# barrier -- mouse and keyboard sharing utility
# Copyright (C) 2012-2016 Symless Ltd.
# Copyright (C) 2009 Nick Bolton
#
# This package is free software; you can redistribute it and/or
# modify it under the terms of the GNU General Public License
# found in the file LICENSE that should have accompanied this file.
#
# This package is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.

if (WIN32)
    file(GLOB headers "MSWindows*.h" "ImmuneKeysReader.h" "synwinhk.h")
    file(GLOB sources "MSWindows*.cpp" "ImmuneKeysReader.cpp")
elseif (APPLE)
    file(GLOB headers "OSX*.h" "IOSX*.h")
    file(GLOB sources "OSX*.cpp" "IOSX*.cpp" "OSX*.m" "OSX*.mm")
elseif (UNIX)
    file(GLOB headers "XWindows*.h" "UnixScreen.h" "Wayland*.h" "IWaylandConnection.h")
    file(GLOB sources "XWindows*.cpp" "UnixScreen.cpp" "WaylandSession.cpp" "WaylandKeyMap.cpp" "WaylandPointerBarriers.cpp" "WaylandScreen.cpp" "WaylandKeyState.cpp")
    if (WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER)
        set(WAYLAND_PROTO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/protocols")
        set(WAYLAND_PROTO_OUT "${CMAKE_CURRENT_BINARY_DIR}/protocols")
        file(MAKE_DIRECTORY "${WAYLAND_PROTO_OUT}")
        set(WAYLAND_PROTO_XML
            wlr-virtual-pointer-unstable-v1.xml
            virtual-keyboard-unstable-v1.xml
            fake-input.xml)
        foreach(xml ${WAYLAND_PROTO_XML})
            get_filename_component(base "${xml}" NAME_WE)
            set(client_header "${WAYLAND_PROTO_OUT}/${base}-client.h")
            set(server_header "${WAYLAND_PROTO_OUT}/${base}-server.h")
            set(protocol_code "${WAYLAND_PROTO_OUT}/${base}-protocol.c")
            execute_process(
                COMMAND "${WAYLAND_SCANNER}" client-header "${WAYLAND_PROTO_DIR}/${xml}" "${client_header}"
                RESULT_VARIABLE wayland_scanner_result)
            if (NOT wayland_scanner_result EQUAL 0)
                message(FATAL_ERROR "wayland-scanner client-header failed on ${xml}")
            endif()
            execute_process(
                COMMAND "${WAYLAND_SCANNER}" server-header "${WAYLAND_PROTO_DIR}/${xml}" "${server_header}"
                RESULT_VARIABLE wayland_scanner_result)
            if (NOT wayland_scanner_result EQUAL 0)
                message(FATAL_ERROR "wayland-scanner server-header failed on ${xml}")
            endif()
            execute_process(
                COMMAND "${WAYLAND_SCANNER}" private-code "${WAYLAND_PROTO_DIR}/${xml}" "${protocol_code}"
                RESULT_VARIABLE wayland_scanner_result)
            if (NOT wayland_scanner_result EQUAL 0)
                message(FATAL_ERROR "wayland-scanner private-code failed on ${xml}")
            endif()
            list(APPEND sources "${protocol_code}")
        endforeach()
        list(APPEND sources "WaylandClient.cpp" "WaylandEventQueueBuffer.cpp")
        list(APPEND inc "${WAYLAND_PROTO_OUT}" ${WAYLAND_CLIENT_INCLUDE_DIRS})
        list(APPEND libs ${WAYLAND_CLIENT_LIBRARIES})
        set(BARRIER_WAYLAND_PROTOCOL_DIR "${WAYLAND_PROTO_OUT}" CACHE INTERNAL "Generated Wayland protocol headers")
    endif()
endif()

if (BARRIER_ADD_HEADERS)
    list(APPEND sources ${headers})
endif()

if (APPLE)
    list(APPEND inc
        /System/Library/Frameworks
    )
endif()

include_directories(${inc})
add_library(platform STATIC ${sources})
target_link_libraries(platform client ${libs})

if (UNIX)
    target_link_libraries(platform io net ipc synlib client ${libs})
endif()

if (APPLE)
    find_library(COCOA_LIBRARY Cocoa)
    target_link_libraries(platform ${COCOA_LIBRARY})
endif()
