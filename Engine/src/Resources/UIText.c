#include "UIText.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Core/Identifier.h"
#include "Math/FMath.h"
#include "Math/Transform.h"
#include "Renderer/CrystalDef.inl"
#include "Renderer/CrystalFrontend.h"

#include "Systems/FontSystem.h"
#include "Systems/ShaderSystem.h"

void RegenerateGeometry(UIText* Text);

Bool8 UITextCreate(UITextType Type, const char* FontName, UInt16 FontSize, const char* TextContent, UIText* OutText) {
    if (!FontName || !TextContent || !OutText) {
        FLERROR("UITextCreate requires a valid pointer to FontName, TextContent and OutText");
        return false;
    }

    FMZeroMemory(OutText, sizeof(UIText));

    // Assign the type first
    OutText->Type = Type;

    // Acquire the font of the correct type and assign its internal data.
    // This also gets the atlas texture.
    if (!FontSystemAcquire(FontName, FontSize, OutText)) {
        FLERROR("Unable to acquire font: '%s'. UIText cannot be created.", FontName);
        return false;
    }

    OutText->Text = StringDuplicate(TextContent);
    OutText->Transform = TransformCreate();

    OutText->InstanceID = InvalidID;
    OutText->RenderFrameNumber = InvalidIDUInt64;

    static const UInt64 QuadSize = (sizeof(Vertex2D) * 4);

    UInt32 TextLength = StringLength(OutText->Text);
    // In the case of an empty string, cannot create an empty buffer so just create enough to hold one for now.
    if (TextLength < 1) {
        TextLength = 1;
    }

    // Acquire resources for font texture map.
    Shader* UIShader = ShaderSystemGet("Shader.Builtin.UI");  // TODO: text shader.
    TextureMap* FontMaps[1] = {&OutText->Font->Atlas};
    if (!CrystalShaderAcquireInstanceResources(UIShader, FontMaps, &OutText->InstanceID)) {
        FLFATAL("Unable to acquire shader resources for font texture map.");
        return false;
    }

    // Generate the vertex buffer.
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_VERTEX, TextLength * QuadSize, false, &OutText->VertexBuffer)) {
        FLERROR("UITextCreate failed to create vertex renderbuffer.");
        return false;
    }
    if (!CrystalRenderbufferBind(&OutText->VertexBuffer, 0)) {
        FLERROR("UITextCreate failed to bind vertex renderbuffer.");
        return false;
    }

    // Generate an index buffer.
    static const UInt8 QuadIndexSize = sizeof(UInt32) * 6;
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_INDEX, TextLength * QuadIndexSize, false, &OutText->IndexBuffer)) {
        FLERROR("UITextCreate failed to create index renderbuffer.");
        return false;
    }
    if (!CrystalRenderbufferBind(&OutText->IndexBuffer, 0)) {
        FLERROR("UITextCreate failed to bind index renderbuffer.");
        return false;
    }

    // Verify atlas has the glyphs needed.
    if (!FontSystemVerifyAtlas(OutText->Font, TextContent)) {
        FLERROR("Font atlas verification failed.");
        return false;
    }

    // Generate geometry.
    RegenerateGeometry(OutText);

    OutText->UniqueID = IdentifierAcquireNewID(OutText);

    return true;
}

void UITextDestroy(UIText* Text) {
    if (Text) {
        IdentifierReleaseID(Text->UniqueID);
        if (Text->Text) {
            UInt32 TextLength = StringLength(Text->Text);
            FMFree(Text->Text, sizeof(char) * (TextLength + 1), MEMORY_TAG_STRING);
            Text->Text = 0;
        }

        // Destroy buffers.
        CrystalRenderbufferDestroy(&Text->VertexBuffer);
        CrystalRenderbufferDestroy(&Text->IndexBuffer);

        // Release resources for font texture map.
        Shader* UIShader = ShaderSystemGet("Shader.Builtin.UI");  // TODO: text shader.
        if (!CrystalShaderReleaseInstanceResources(UIShader, Text->InstanceID)) {
            FLFATAL("Unable to release shader resources for font texture map.");
        }
    }
    FMZeroMemory(Text, sizeof(UIText));
}

void UITextSetPosition(UIText* UIText, Vec3 Position) {
    TransformSetPosition(&UIText->Transform, Position);
}

void UITextSetText(UIText* UIText, const char* Text) {
    if (UIText && UIText->Text) {
        // If strings are already equal, don't do anything.
        if (StringsEqual(Text, UIText->Text)) {
            return;
        }

        UInt32 TextLength = StringLength(UIText->Text);
        FMFree(UIText->Text, sizeof(char) * (TextLength + 1), MEMORY_TAG_STRING);
        UIText->Text = StringDuplicate(Text);

        // Verify atlas has the glyphs needed.
        if (!FontSystemVerifyAtlas(UIText->Font, Text)) {
            FLERROR("Font atlas verification failed.");
        }

        RegenerateGeometry(UIText);
    }
}

void UITextDraw(UIText* UIText) {
    // TODO: utf8 length
    UInt32 TextLength = StringLength(UIText->Text);
    if (TextLength > 0) {
        static const UInt64 QuadVertCount = 4;
        if (!CrystalRenderbufferDraw(&UIText->VertexBuffer, 0, TextLength * QuadVertCount, true)) {
            FLERROR("Failed to draw UI font vertex buffer.");
        }

        static const UInt8 QuadIndexCount = 6;
        if (!CrystalRenderbufferDraw(&UIText->IndexBuffer, 0, TextLength * QuadIndexCount, false)) {
            FLERROR("Failed to draw UI font index buffer.");
        }
    }
}

void RegenerateGeometry(UIText* Text) {
    // Get the UTF-8 string length
    UInt32 TextLengthUTF8 = StringUTF8Length(Text->Text);
    // Also get the length in characters.
    UInt32 CharLength = StringLength(Text->Text);

    // Don't try to regenerate geometry for something that doesn't have any text.
    if (TextLengthUTF8 < 1) {
        return;
    }

    // Calculate buffer sizes.
    static const UInt64 VertsPerQuad = 4;
    static const UInt8 IndicesPerQuad = 6;
    UInt64 VertexBufferSize = sizeof(Vertex2D) * VertsPerQuad * TextLengthUTF8;
    UInt64 IndexBufferSize = sizeof(UInt32) * IndicesPerQuad * TextLengthUTF8;

    // Resize the vertex buffer, but only if larger.
    if (VertexBufferSize > Text->VertexBuffer.TotalSize) {
        if (!CrystalRenderbufferResize(&Text->VertexBuffer, VertexBufferSize)) {
            FLERROR("RegenerateGeometry for UI text failed to resize vertex renderbuffer.");
            return;
        }
    }

    // Resize the index buffer, but only if larger.
    if (IndexBufferSize > Text->IndexBuffer.TotalSize) {
        if (!CrystalRenderbufferResize(&Text->IndexBuffer, IndexBufferSize)) {
            FLERROR("RegenerateGeometry for ui text failed to resize index renderbuffer.");
            return;
        }
    }

    // Generate new geometry for each character.
    Float32 x = 0;
    Float32 y = 0;
    // Temp arrays to hold vertex/index data.
    Vertex2D* VertexBufferData = FMAllocate(VertexBufferSize, MEMORY_TAG_ARRAY);
    UInt32* IndexBufferData = FMAllocate(IndexBufferSize, MEMORY_TAG_ARRAY);

    // Take the length in chars and get the correct codepoint from it.
    for (UInt32 Char = 0, UTF8Char = 0; Char < CharLength; ++Char) {
        Int32 Codepoint = Text->Text[Char];

        // Continue to next line for newline.
        if (Codepoint == '\n') {
            x = 0;
            y += Text->Font->LineHeight;
            // Increment utf-8 character count.
            UTF8Char++;
            continue;
        }

        if (Codepoint == '\t') {
            x += Text->Font->TabXAdvance;
            UTF8Char++;
            continue;
        }

        // NOTE: UTF-8 codepoint handling.
        UInt8 Advance = 0;
        if (!BytesToCodepoint(Text->Text, Char, &Codepoint, &Advance)) {
            FLWARN("Invalid UTF-8 found in string, using unknown codepoint of -1");
            Codepoint = -1;
        }

        FontGlyph* Glyph = 0;
        for (UInt32 i = 0; i < Text->Font->GlyphCount; ++i) {
            if (Text->Font->Glyphs[i].Codepoint == Codepoint) {
                Glyph = &Text->Font->Glyphs[i];
                break;
            }
        }

        if (!Glyph) {
            // If not found, use the codepoint -1
            Codepoint = -1;
            for (UInt32 i = 0; i < Text->Font->GlyphCount; ++i) {
                if (Text->Font->Glyphs[i].Codepoint == Codepoint) {
                    Glyph = &Text->Font->Glyphs[i];
                    break;
                }
            }
        }

        if (Glyph) {
            // Found the glyph. generate points.
            Float32 MinX = x + Glyph->XOffset;
            Float32 MinY = y + Glyph->YOffset;
            Float32 MaxX = MinX + Glyph->Width;
            Float32 MaxY = MinY + Glyph->Height;
            Float32 TextureMinX = (Float32)Glyph->X / Text->Font->AtlasSizeX;
            Float32 TextureMaxX = (Float32)(Glyph->X + Glyph->Width) / Text->Font->AtlasSizeX;
            Float32 TextureMinY = (Float32)Glyph->Y / Text->Font->AtlasSizeY;
            Float32 TextureMaxY = (Float32)(Glyph->Y + Glyph->Height) / Text->Font->AtlasSizeY;
            // Float32 TrackingOffset = -1.5f;
            // Flip the y axis for system text
            if (Text->Type == UI_TEXT_TYPE_SYSTEM) {
                TextureMinY = 1.0f - TextureMinY;
                TextureMaxY = 1.0f - TextureMaxY;
            }

            Vertex2D Point0 = (Vertex2D){Vec2Create(MinX, MinY), Vec2Create(TextureMinX, TextureMinY)};
            Vertex2D Point1 = (Vertex2D){Vec2Create(MaxX, MinY), Vec2Create(TextureMaxX, TextureMinY)};
            Vertex2D Point2 = (Vertex2D){Vec2Create(MaxX, MaxY), Vec2Create(TextureMaxX, TextureMaxY)};
            Vertex2D Point3 = (Vertex2D){Vec2Create(MinX, MaxY), Vec2Create(TextureMinX, TextureMaxY)};

            VertexBufferData[(UTF8Char * 4) + 0] = Point0;  // 0    3
            VertexBufferData[(UTF8Char * 4) + 1] = Point2;  //
            VertexBufferData[(UTF8Char * 4) + 2] = Point3;  //
            VertexBufferData[(UTF8Char * 4) + 3] = Point1;  // 2    1

            // Try to find kerning
            Int32 Kerning = 0;

            // Get the offset of the next character. If there is no advance, move forward one,
            // otherwise use advance as-is.
            UInt32 Offset = Char + Advance;  //(advance < 1 ? 1 : advance);
            if (Offset < TextLengthUTF8 - 1) {
                // Get the next codepoint.
                Int32 NextCodepoint = 0;
                UInt8 AdvanceNext = 0;

                if (!BytesToCodepoint(Text->Text, Offset, &NextCodepoint, &AdvanceNext)) {
                    FLWARN("Invalid UTF-8 found in string, using unknown Codepoint of -1");
                    Codepoint = -1;
                } else {
                    for (UInt32 i = 0; i < Text->Font->KerningCount; ++i) {
                        FontKerning* FontKernings = &Text->Font->Kernings[i];
                        if (FontKernings->Codepoint0 == Codepoint && FontKernings->Codepoint1 == NextCodepoint) {
                            Kerning = FontKernings->Amount;
                        }
                    }
                }
            }
            x += (Glyph->XAdvance + Kerning); // + TrackingOffset;

        } else {
            FLERROR("Unable to find unknown codepoint. Skipping.");
            // Increment utf-8 character count.
            UTF8Char++;
            continue;
        }

        // Index data 210301
        IndexBufferData[(UTF8Char * 6) + 0] = (UTF8Char * 4) + 2;
        IndexBufferData[(UTF8Char * 6) + 1] = (UTF8Char * 4) + 1;
        IndexBufferData[(UTF8Char * 6) + 2] = (UTF8Char * 4) + 0;
        IndexBufferData[(UTF8Char * 6) + 3] = (UTF8Char * 4) + 3;
        IndexBufferData[(UTF8Char * 6) + 4] = (UTF8Char * 4) + 0;
        IndexBufferData[(UTF8Char * 6) + 5] = (UTF8Char * 4) + 1;

        // Now advance c
        Char += Advance - 1;  // Subtracting 1 because the loop always increments once for single-byte anyway.
        // Increment utf-8 character count.
        UTF8Char++;
    }

    // Load up the data.
    Bool8 VertexLoadResult = CrystalRenderbufferLoadRange(&Text->VertexBuffer, 0, VertexBufferSize, VertexBufferData);
    Bool8 IndexLoadResult = CrystalRenderbufferLoadRange(&Text->IndexBuffer, 0, IndexBufferSize, IndexBufferData);

    // Clean up.
    FMFree(VertexBufferData, VertexBufferSize, MEMORY_TAG_ARRAY);
    FMFree(IndexBufferData, IndexBufferSize, MEMORY_TAG_ARRAY);

    // Verify results.
    if (!VertexLoadResult) {
        FLERROR("RegenerateGeometry failed to load data into vertex buffer range.");
    }
    if (!IndexLoadResult) {
        FLERROR("RegenerateGeometry failed to load data into index buffer range.");
    }
}