#include "Keymap.h"
#include "Core/Memory.h"

Keymap KeymapCreate() {
    Keymap Map;
    FMZeroMemory(&Map, sizeof(Keymap));

    Map.OverridesAll = false;

    for (UInt32 i = 0; i < MaxKeys; ++i) {
        Map.Entries[i].Bindings = 0;
        Map.Entries[i].Key = i;
    }

    return Map;
}

void KeymapBindingAdd(Keymap* Map, Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, void* UserData, PFN_KeybindCallback Callback) {
    if (Map) {
        KeymapEntry* Entry = &Map->Entries[Key];
        KeymapBinding* Node = Entry->Bindings;
        KeymapBinding* Previous = Entry->Bindings;
        while (Node) {
            Previous = Node;
            Node = Node->Next;
        }

        KeymapBinding* NewEntry = FMAllocate(sizeof(KeymapBinding), MEMORY_TAG_UNKNOWN);
        NewEntry->Callback = Callback;
        NewEntry->Modifiers = Modifiers;
        NewEntry->Type = Type;
        NewEntry->Next = 0;
        NewEntry->UserData = UserData;

        if (Previous) {
            Previous->Next = NewEntry;
        } else {
            Entry->Bindings = NewEntry;
        }
    }
}

void KeymapBindingRemove(Keymap* Map, Keys Key, KeymapEntryBindType Type, KeymapModifier Modifiers, PFN_KeybindCallback Callback) {
    if (Map) {
        KeymapEntry* Entry = &Map->Entries[Key];
        KeymapBinding* Node = Entry->Bindings;
        KeymapBinding* Previous = Entry->Bindings;
        while (Node) {
            if (Node->Callback == Callback && Node->Modifiers == Modifiers && Node->Type == Type) {
                // Remove it
                Previous->Next = Node->Next;
                FMFree(Node, sizeof(KeymapBinding), MEMORY_TAG_UNKNOWN);
                return;
            }
            Previous = Node;
            Node = Node->Next;
        }
    }
}