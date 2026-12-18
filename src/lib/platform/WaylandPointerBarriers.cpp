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

#include "platform/WaylandPointerBarriers.h"

#include "barrier/protocol_types.h"

namespace {

struct Interval {
    int32_t begin;
    int32_t end;
};

std::vector<Interval>
subtractIntervals(Interval base, const std::vector<Interval>& cuts)
{
    std::vector<Interval> spans;
    if (base.end <= base.begin) {
        return spans;
    }
    spans.push_back(base);
    for (size_t c = 0; c < cuts.size(); ++c) {
        const Interval& cut = cuts[c];
        std::vector<Interval> next;
        for (size_t s = 0; s < spans.size(); ++s) {
            const Interval& span = spans[s];
            if (cut.end <= span.begin || cut.begin >= span.end) {
                next.push_back(span);
                continue;
            }
            if (cut.begin > span.begin) {
                Interval left;
                left.begin = span.begin;
                left.end = cut.begin;
                next.push_back(left);
            }
            if (cut.end < span.end) {
                Interval right;
                right.begin = cut.end;
                right.end = span.end;
                next.push_back(right);
            }
        }
        spans.swap(next);
    }
    return spans;
}

bool
rangesOverlap(int32_t a0, int32_t a1, int32_t b0, int32_t b1, Interval& overlap)
{
    overlap.begin = a0 > b0 ? a0 : b0;
    overlap.end = a1 < b1 ? a1 : b1;
    return overlap.end > overlap.begin;
}

void
addBarrier(std::vector<WaylandPointerBarrier>& out, uint32_t& nextId,
    const WaylandZone& zone, uint32_t side, int32_t x1, int32_t y1,
    int32_t x2, int32_t y2)
{
    if (x1 == x2 && y1 == y2) {
        return;
    }
    WaylandPointerBarrier barrier;
    barrier.id = nextId++;
    barrier.zoneId = zone.id;
    barrier.x1 = x1;
    barrier.y1 = y1;
    barrier.x2 = x2;
    barrier.y2 = y2;
    barrier.side = side;
    out.push_back(barrier);
}

} // namespace

std::vector<WaylandPointerBarrier>
waylandPointerBarriersForSides(const std::vector<WaylandZone>& zones,
    uint32_t activeSides)
{
    std::vector<WaylandPointerBarrier> barriers;
    uint32_t nextId = 1;
    for (size_t i = 0; i < zones.size(); ++i) {
        const WaylandZone& zone = zones[i];
        if (zone.width <= 0 || zone.height <= 0) {
            continue;
        }

        const bool wantLeft = (activeSides & kLeftMask) != 0;
        const bool wantRight = (activeSides & kRightMask) != 0;
        const bool wantTop = (activeSides & kTopMask) != 0;
        const bool wantBottom = (activeSides & kBottomMask) != 0;
        if (!wantLeft && !wantRight && !wantTop && !wantBottom) {
            continue;
        }

        std::vector<Interval> leftCuts;
        std::vector<Interval> rightCuts;
        std::vector<Interval> topCuts;
        std::vector<Interval> bottomCuts;
        for (size_t j = 0; j < zones.size(); ++j) {
            if (i == j) {
                continue;
            }
            const WaylandZone& other = zones[j];
            if (other.width <= 0 || other.height <= 0) {
                continue;
            }
            Interval overlap;
            if (other.x + other.width == zone.x &&
                rangesOverlap(zone.y, zone.y + zone.height,
                    other.y, other.y + other.height, overlap)) {
                leftCuts.push_back(overlap);
            }
            if (other.x == zone.x + zone.width &&
                rangesOverlap(zone.y, zone.y + zone.height,
                    other.y, other.y + other.height, overlap)) {
                rightCuts.push_back(overlap);
            }
            if (other.y + other.height == zone.y &&
                rangesOverlap(zone.x, zone.x + zone.width,
                    other.x, other.x + other.width, overlap)) {
                topCuts.push_back(overlap);
            }
            if (other.y == zone.y + zone.height &&
                rangesOverlap(zone.x, zone.x + zone.width,
                    other.x, other.x + other.width, overlap)) {
                bottomCuts.push_back(overlap);
            }
        }

        if (wantLeft) {
            Interval base;
            base.begin = zone.y;
            base.end = zone.y + zone.height;
            std::vector<Interval> free = subtractIntervals(base, leftCuts);
            for (size_t n = 0; n < free.size(); ++n) {
                addBarrier(barriers, nextId, zone, kLeft,
                    zone.x, free[n].begin, zone.x, free[n].end);
            }
        }
        if (wantRight) {
            Interval base;
            base.begin = zone.y;
            base.end = zone.y + zone.height;
            std::vector<Interval> free = subtractIntervals(base, rightCuts);
            const int32_t x = zone.x + zone.width;
            for (size_t n = 0; n < free.size(); ++n) {
                addBarrier(barriers, nextId, zone, kRight,
                    x, free[n].begin, x, free[n].end);
            }
        }
        if (wantTop) {
            Interval base;
            base.begin = zone.x;
            base.end = zone.x + zone.width;
            std::vector<Interval> free = subtractIntervals(base, topCuts);
            for (size_t n = 0; n < free.size(); ++n) {
                addBarrier(barriers, nextId, zone, kTop,
                    free[n].begin, zone.y, free[n].end, zone.y);
            }
        }
        if (wantBottom) {
            Interval base;
            base.begin = zone.x;
            base.end = zone.x + zone.width;
            std::vector<Interval> free = subtractIntervals(base, bottomCuts);
            const int32_t y = zone.y + zone.height;
            for (size_t n = 0; n < free.size(); ++n) {
                addBarrier(barriers, nextId, zone, kBottom,
                    free[n].begin, y, free[n].end, y);
            }
        }
    }
    return barriers;
}
