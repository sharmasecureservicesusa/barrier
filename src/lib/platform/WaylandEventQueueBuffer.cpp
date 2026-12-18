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

#include "platform/WaylandEventQueueBuffer.h"

#include "platform/WaylandClient.h"
#include "mt/Thread.h"

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

class EventQueueTimer { };

WaylandEventQueueBuffer::WaylandEventQueueBuffer(WaylandClient* client, IEventQueue* events) :
    m_client(client),
    m_events(events),
    m_pipe()
{
    m_pipe[0] = -1;
    m_pipe[1] = -1;
    if (pipe(m_pipe) == 0) {
        for (int i = 0; i < 2; ++i) {
            int flags = fcntl(m_pipe[i], F_GETFL);
            if (flags >= 0) {
                fcntl(m_pipe[i], F_SETFL, flags | O_NONBLOCK);
            }
        }
    }
}

WaylandEventQueueBuffer::~WaylandEventQueueBuffer()
{
    if (m_pipe[0] >= 0) {
        close(m_pipe[0]);
    }
    if (m_pipe[1] >= 0) {
        close(m_pipe[1]);
    }
}

void
WaylandEventQueueBuffer::waitForEvent(double timeout)
{
    Thread::testCancel();
    if (m_client == NULL) {
        return;
    }
    char discarded[16];
    if (m_pipe[0] >= 0) {
        while (read(m_pipe[0], discarded, sizeof(discarded)) > 0) {
        }
    }

    // prepareRead fails while events are already queued. If the display is
    // dead it keeps failing; don't spin the event loop in that case.
    int spins = 0;
    while (!m_client->prepareRead()) {
        m_client->dispatchPending();
        if (++spins > 16) {
            return;
        }
    }
    m_client->flush();
    if (!m_posted.empty()) {
        m_client->cancelRead();
        return;
    }

    pollfd pfds[2];
    nfds_t count = 0;
    int waylandIndex = -1;
    int pipeIndex = -1;
    if (m_client->fd() >= 0) {
        waylandIndex = static_cast<int>(count);
        pfds[count].fd = m_client->fd();
        pfds[count].events = POLLIN;
        pfds[count].revents = 0;
        ++count;
    }
    if (m_pipe[0] >= 0) {
        pipeIndex = static_cast<int>(count);
        pfds[count].fd = m_pipe[0];
        pfds[count].events = POLLIN;
        pfds[count].revents = 0;
        ++count;
    }
    int milliseconds = timeout < 0.0 ? -1 : static_cast<int>(timeout * 1000.0);
    if (count > 0) {
        poll(pfds, count, milliseconds);
    }
    bool readable = waylandIndex >= 0 &&
        (pfds[waylandIndex].revents & (POLLIN | POLLHUP)) != 0;
    if (readable) {
        m_client->readEvents();
    }
    else {
        m_client->cancelRead();
    }
    m_client->dispatchPending();
    (void)pipeIndex;
}

IEventQueueBuffer::Type
WaylandEventQueueBuffer::getEvent(Event&, UInt32& dataID)
{
    if (m_posted.empty()) {
        return kNone;
    }
    dataID = m_posted.front();
    m_posted.pop_front();
    if (m_pipe[0] >= 0) {
        char byte = 0;
        ssize_t ignored = read(m_pipe[0], &byte, 1);
        (void)ignored;
    }
    return kUser;
}

bool
WaylandEventQueueBuffer::addEvent(UInt32 dataID)
{
    m_posted.push_back(dataID);
    if (m_pipe[1] >= 0) {
        char byte = 0;
        ssize_t ignored = write(m_pipe[1], &byte, 1);
        (void)ignored;
    }
    return true;
}

bool
WaylandEventQueueBuffer::isEmpty() const
{
    return m_posted.empty();
}

EventQueueTimer*
WaylandEventQueueBuffer::newTimer(double, bool) const
{
    return new EventQueueTimer;
}

void
WaylandEventQueueBuffer::deleteTimer(EventQueueTimer* timer) const
{
    delete timer;
}
