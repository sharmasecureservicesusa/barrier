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

#include "barrier/KeyMap.h"

namespace {

struct EvdevEntry {
    KeyID id;
    uint16_t code;
    KeyModifierMask required;
    KeyModifierMask sensitive;
};

const KeyModifierMask kShiftSensitive = KeyModifierShift;
const KeyModifierMask kLetterSensitive = KeyModifierShift | KeyModifierCapsLock;

void
addKey(barrier::KeyMap& map, KeyID id, KeyButton button,
    KeyModifierMask required, KeyModifierMask sensitive)
{
    barrier::KeyMap::KeyItem item;
    item.m_id = id;
    item.m_group = 0;
    item.m_button = button;
    item.m_required = required;
    item.m_sensitive = sensitive;
    item.m_generates = 0;
    item.m_dead = false;
    item.m_lock = false;
    item.m_client = 0;
    barrier::KeyMap::initModifierKey(item);
    map.addKeyEntry(item);
}

void
addPair(barrier::KeyMap& map, KeyID base, KeyID shifted, uint16_t code,
    KeyModifierMask sensitive)
{
    addKey(map, base, code, 0, sensitive);
    if (shifted != kKeyNone) {
        addKey(map, shifted, code, KeyModifierShift, sensitive);
    }
}

uint16_t
letterCode(char lower)
{
    // linux KEY_* for a US keyboard. A-L are not the same run as M-Z.
    static const char kLetters[] = "abcdefghijklmnopqrstuvwxyz";
    static const uint16_t kCodes[] = {
        30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38,
        50, 49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 21, 44
    };
    for (int i = 0; kLetters[i] != '\0'; ++i) {
        if (kLetters[i] == lower) {
            return kCodes[i];
        }
    }
    return 0;
}

const EvdevEntry*
findEntry(KeyID id)
{
    // Function, editing and modifier keys. Letters and symbols are handled
    // separately so the table stays the keys that are not ASCII.
    static const EvdevEntry kEntries[] = {
        { kKeyEscape, 1, 0, 0 },
        { kKeyBackSpace, 14, 0, 0 },
        { kKeyTab, 15, 0, 0 },
        { kKeyReturn, 28, 0, 0 },
        { kKeyControl_L, 29, 0, 0 },
        { kKeyShift_L, 42, 0, 0 },
        { kKeyShift_R, 54, 0, 0 },
        { kKeyControl_R, 97, 0, 0 },
        { kKeyAlt_L, 56, 0, 0 },
        { kKeyAlt_R, 100, 0, 0 },
        { kKeyAltGr, 100, 0, 0 },
        { kKeySuper_L, 125, 0, 0 },
        { kKeySuper_R, 126, 0, 0 },
        { kKeyMeta_L, 125, 0, 0 },
        { kKeyMeta_R, 126, 0, 0 },
        { kKeyCapsLock, 58, 0, 0 },
        { kKeyNumLock, 69, 0, 0 },
        { kKeyScrollLock, 70, 0, 0 },
        { kKeyF1, 59, 0, 0 },
        { kKeyF2, 60, 0, 0 },
        { kKeyF3, 61, 0, 0 },
        { kKeyF4, 62, 0, 0 },
        { kKeyF5, 63, 0, 0 },
        { kKeyF6, 64, 0, 0 },
        { kKeyF7, 65, 0, 0 },
        { kKeyF8, 66, 0, 0 },
        { kKeyF9, 67, 0, 0 },
        { kKeyF10, 68, 0, 0 },
        { kKeyF11, 87, 0, 0 },
        { kKeyF12, 88, 0, 0 },
        { kKeyHome, 102, 0, 0 },
        { kKeyUp, 103, 0, 0 },
        { kKeyPageUp, 104, 0, 0 },
        { kKeyLeft, 105, 0, 0 },
        { kKeyRight, 106, 0, 0 },
        { kKeyEnd, 107, 0, 0 },
        { kKeyDown, 108, 0, 0 },
        { kKeyPageDown, 109, 0, 0 },
        { kKeyInsert, 110, 0, 0 },
        { kKeyDelete, 111, 0, 0 },
        { kKeyPause, 119, 0, 0 },
        { kKeyPrint, 99, 0, 0 },
        { kKeyMenu, 139, 0, 0 },
        { kKeyKP_Enter, 96, 0, 0 },
        { kKeyKP_Multiply, 55, 0, 0 },
        { kKeyKP_Divide, 98, 0, 0 },
        { kKeyKP_Add, 78, 0, 0 },
        { kKeyKP_Subtract, 74, 0, 0 },
        { kKeyKP_Decimal, 83, 0, 0 },
        { kKeyKP_Equal, 117, 0, 0 },
        { kKeyKP_0, 82, 0, 0 },
        { kKeyKP_1, 79, 0, 0 },
        { kKeyKP_2, 80, 0, 0 },
        { kKeyKP_3, 81, 0, 0 },
        { kKeyKP_4, 75, 0, 0 },
        { kKeyKP_5, 76, 0, 0 },
        { kKeyKP_6, 77, 0, 0 },
        { kKeyKP_7, 71, 0, 0 },
        { kKeyKP_8, 72, 0, 0 },
        { kKeyKP_9, 73, 0, 0 },
        { kKeyAudioMute, 113, 0, 0 },
        { kKeyAudioDown, 114, 0, 0 },
        { kKeyAudioUp, 115, 0, 0 },
        { kKeyAudioNext, 163, 0, 0 },
        { kKeyAudioPrev, 165, 0, 0 },
        { kKeyAudioPlay, 164, 0, 0 },
        { kKeyAudioStop, 166, 0, 0 },
        { kKeyBrightnessDown, 224, 0, 0 },
        { kKeyBrightnessUp, 225, 0, 0 },
        { kKeyNone, 0, 0, 0 }
    };
    for (int i = 0; kEntries[i].id != kKeyNone; ++i) {
        if (kEntries[i].id == id && kEntries[i].code != 0) {
            return &kEntries[i];
        }
    }
    return NULL;
}

struct SymbolPair {
    char base;
    char shifted;
    uint16_t code;
};

const SymbolPair kSymbols[] = {
    { '1', '!', 2 },
    { '2', '@', 3 },
    { '3', '#', 4 },
    { '4', '$', 5 },
    { '5', '%', 6 },
    { '6', '^', 7 },
    { '7', '&', 8 },
    { '8', '*', 9 },
    { '9', '(', 10 },
    { '0', ')', 11 },
    { '-', '_', 12 },
    { '=', '+', 13 },
    { '[', '{', 26 },
    { ']', '}', 27 },
    { '\\', '|', 43 },
    { ';', ':', 39 },
    { '\'', '"', 40 },
    { '`', '~', 41 },
    { ',', '<', 51 },
    { '.', '>', 52 },
    { '/', '?', 53 },
    { ' ', 0, 57 },
    { 0, 0, 0 }
};

uint16_t
symbolCode(KeyID id, bool* shifted)
{
    if (id > 0x7f) {
        return 0;
    }
    char ch = static_cast<char>(id);
    for (int i = 0; kSymbols[i].code != 0; ++i) {
        if (kSymbols[i].base == ch) {
            *shifted = false;
            return kSymbols[i].code;
        }
        if (kSymbols[i].shifted != 0 && kSymbols[i].shifted == ch) {
            *shifted = true;
            return kSymbols[i].code;
        }
    }
    return 0;
}

} // namespace

uint16_t
waylandEvdevKeycode(KeyID id)
{
    if (id >= 'a' && id <= 'z') {
        return letterCode(static_cast<char>(id));
    }
    if (id >= 'A' && id <= 'Z') {
        return letterCode(static_cast<char>(id - 'A' + 'a'));
    }
    bool shifted = false;
    uint16_t symbol = symbolCode(id, &shifted);
    if (symbol != 0) {
        return symbol;
    }
    const EvdevEntry* entry = findEntry(id);
    return entry == NULL ? 0 : entry->code;
}

uint32_t
waylandXkbKeycode(KeyID id)
{
    uint16_t evdev = waylandEvdevKeycode(id);
    if (evdev == 0) {
        return 0;
    }
    return static_cast<uint32_t>(evdev) + 8u;
}

uint32_t
waylandEvdevButton(ButtonID id)
{
    switch (id) {
    case kButtonLeft:
        return kWaylandBtnLeft;
    case kButtonMiddle:
        return kWaylandBtnMiddle;
    case kButtonRight:
        return kWaylandBtnRight;
    case kButtonExtra0:
        return 0x113; // BTN_SIDE
    case kButtonExtra1:
        return 0x114; // BTN_EXTRA
    default:
        return 0;
    }
}

void
waylandPopulateKeyMap(barrier::KeyMap& keyMap)
{
    for (char lower = 'a'; lower <= 'z'; ++lower) {
        uint16_t code = letterCode(lower);
        KeyID base = static_cast<KeyID>(lower);
        KeyID upper = static_cast<KeyID>(lower - 'a' + 'A');
        addPair(keyMap, base, upper, code, kLetterSensitive);
    }
    for (int i = 0; kSymbols[i].code != 0; ++i) {
        KeyID shifted = kSymbols[i].shifted == 0
            ? kKeyNone
            : static_cast<KeyID>(kSymbols[i].shifted);
        addPair(keyMap, static_cast<KeyID>(kSymbols[i].base), shifted,
            kSymbols[i].code, kShiftSensitive);
    }

    static const KeyID kPlain[] = {
        kKeyEscape, kKeyBackSpace, kKeyTab, kKeyReturn, kKeyF1, kKeyF2,
        kKeyF3, kKeyF4, kKeyF5, kKeyF6, kKeyF7, kKeyF8, kKeyF9, kKeyF10,
        kKeyF11, kKeyF12, kKeyHome, kKeyUp, kKeyPageUp, kKeyLeft, kKeyRight,
        kKeyEnd, kKeyDown, kKeyPageDown, kKeyInsert, kKeyDelete, kKeyPause,
        kKeyPrint, kKeyMenu, kKeyKP_Enter, kKeyKP_Multiply, kKeyKP_Divide,
        kKeyKP_Add, kKeyKP_Subtract, kKeyKP_Decimal, kKeyKP_Equal, kKeyKP_0,
        kKeyKP_1, kKeyKP_2, kKeyKP_3, kKeyKP_4, kKeyKP_5, kKeyKP_6, kKeyKP_7,
        kKeyKP_8, kKeyKP_9, kKeyAudioMute, kKeyAudioDown, kKeyAudioUp,
        kKeyAudioNext, kKeyAudioPrev, kKeyAudioPlay, kKeyAudioStop,
        kKeyBrightnessDown, kKeyBrightnessUp
    };
    for (size_t i = 0; i < sizeof(kPlain) / sizeof(kPlain[0]); ++i) {
        uint16_t code = waylandEvdevKeycode(kPlain[i]);
        if (code != 0) {
            addKey(keyMap, kPlain[i], code, 0, 0);
        }
    }

    static const KeyID kModifiers[] = {
        kKeyShift_L, kKeyShift_R, kKeyControl_L, kKeyControl_R, kKeyAlt_L,
        kKeyAlt_R, kKeyAltGr, kKeySuper_L, kKeySuper_R, kKeyMeta_L,
        kKeyMeta_R, kKeyCapsLock, kKeyNumLock, kKeyScrollLock
    };
    for (size_t i = 0; i < sizeof(kModifiers) / sizeof(kModifiers[0]); ++i) {
        uint16_t code = waylandEvdevKeycode(kModifiers[i]);
        if (code != 0) {
            addKey(keyMap, kModifiers[i], code, 0, 0);
        }
    }
}

int
waylandConsumeNotches(int& accumulated, int delta, int notchSize)
{
    if (notchSize <= 0) {
        notchSize = 120;
    }
    accumulated += delta;
    int notches = accumulated / notchSize;
    accumulated -= notches * notchSize;
    return notches;
}
