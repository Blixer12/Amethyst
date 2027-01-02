#pragma once

#include "Defines.h"
#include "Input.h"

typedef enum KeymapModifierBits {
    KEYMAP_MODIFIER_NONE_BIT = 0x0,
    KEYMAP_MODIFIER_SHIFT_BIT = 0x1,
    KEYMAP_MODIFIER_CONTROL_BIT = 0x2,
    KEYMAP_MODIFIER_ALT_BIT = 0x4,
} KeymapModifierBits;

typedef UInt32 KeymapModifier;

typedef enum KeymapEntryBindType {
    /** @brief An undefined mapping that can be overridden. */
    KEYMAP_BIND_TYPE_UNDEFINED = 0x0,
    /** @brief Callback is made when key is initially pressed. */
    KEYMAP_BIND_TYPE_PRESS = 0x1,
    /** @brief Callback is made when key is released. */
    KEYMAP_BIND_TYPE_RELEASE = 0x2,
    /** @brief Callback is made continuously while key is held. */
    KEYMAP_BIND_TYPE_HOLD = 0x4,
    /** @brief Used to disable a key binding on a lower-level map. */
    KEYMAP_BIND_TYPE_UNSET = 0x8
} KeymapEntryBindType;

typedef void (*PFN_KeybindCallback)(Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData);

typedef struct KeymapBinding {
    KeymapEntryBindType Type;
    KeymapModifier Modifiers;
    PFN_KeybindCallback Callback;
    void* UserData;
    struct KeymapBinding* Next;
} KeymapBinding;

typedef struct KeymapEntry {
    Keys Key;
    // Linked list of bindings.
    KeymapBinding* Bindings;
} KeymapEntry;

typedef struct Keymap {
    Bool8 OverridesAll;
    KeymapEntry Entries[MaxKeys];
} Keymap;

FAPI Keymap KeymapCreate();

FAPI void KeymapBindingAdd(Keymap* Map, Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData, PFN_KeybindCallback Callback);
FAPI void KeymapBindingRemove(Keymap* Map, Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, PFN_KeybindCallback Callback);

// Important: Keymaps will replace the existing
// checks for key states in that they will instead
// call callback functions instead.
// Maps will be added onto a stack, where bindings are
// replaced along the way. For example, if the base keymap
// defines the "escape" key as an application quit, then
// another keymap added on re-defines the key to nothing while
// adding a new binding for "a", then "a"'s binding will work,
// and "escape" will do nothing. If "escape" were left undefined
// in the second keymap, the original mapping is left unchanged.
// Maps are appended/removed as expected on a stack.