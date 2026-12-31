#pragma once

#include "Math/MathDef.h"
#include "Resources/ResourceDef.h"
#include "Renderer/CrystalDef.inl"

struct FontData;

typedef enum UITextType {
    UI_TEXT_TYPE_BITMAP,
    UI_TEXT_TYPE_SYSTEM
} UITextType;

typedef struct UIText {
    UInt32 UniqueID;
    UITextType Type;
    struct FontData* Font;
    Renderbuffer VertexBuffer;
    Renderbuffer IndexBuffer;
    char* Text;
    Transform Transform;
    UInt32 InstanceID;
    UInt64 RenderFrameNumber;
} UIText;

FAPI Bool8 UITextCreate(UITextType Type, const char* FontName, UInt16 FontSize, const char* TextContent, UIText* OutText);
FAPI void UITextDestroy(UIText* Text);

FAPI void UITextSetPosition(UIText* UIText, Vec3 Position);
FAPI void UITextSetText(UIText* UIText, const char* Text);

FAPI void UITextDraw(UIText* UIText);