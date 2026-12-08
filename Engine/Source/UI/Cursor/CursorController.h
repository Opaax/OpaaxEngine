#pragma once

#include "Core/Maths/MathTypes.h"
#include "Core/OpaaxTypes.h"
#include "Platform/Window/CursorTypes.h"

namespace Opaax
{
    class  Window;
    struct DecodedImage;

    /** What the game wants of the cursor this frame. */
    struct CursorWish
    {
        // A picture wins over Shape; PictureId names it (the same id, the same picture).
        const DecodedImage* Pixels    = nullptr;
        Uint64              PictureId = 0;
        Vector2F            HotSpot   = { 0.f, 0.f };   // 0-1 fraction of the picture, from its top-left
        float               Size      = 32.f;

        ECursorShape Shape     = ECursorShape::None;
        bool         bVisible  = true;
        bool         bConfined = false;
    };

    // =============================================================================
    // CursorController — puts a CursorWish on a window, asking it only what changed: the window keeps
    //   its cursor between calls, and makes a picture's OS cursor once per size. The picture is made
    //   again at the window's new height. A controller that does not apply (the editor's window)
    //   never calls the window.
    // =============================================================================
    class CursorController
    {
    public:
        /** The window to drive (may be null); bInApply false: it is never called. */
        void Attach(Window* InWindow, bool bInApply);

        /** Asks the window what differs from the last call. InReferenceHeight: the UI's, for the picture's size. */
        void Apply(const CursorWish& InWish, float InReferenceHeight);

        /** Gives the window back as it was: the OS cursor, shown, free. */
        void Release();

        /** Whether calls reach a window. */
        bool IsApplying() const noexcept { return m_Window != nullptr && m_bApply; }

        /** The picture last made, at its pixel size (empty when a shape is shown). */
        const CursorImage& GetBuiltImage() const noexcept { return m_Built; }

    private:
        /** Makes m_Built for InWish at the window's height, when what it depends on changed. */
        void BuildPicture(const CursorWish& InWish, float InReferenceHeight);

        Window* m_Window = nullptr;
        bool    m_bApply = false;

        // What the window was last asked; its own state before any call.
        bool         m_bSentImage    = false;
        Uint64       m_SentImageKey  = 0;
        ECursorShape m_SentShape     = ECursorShape::None;
        bool         m_bSentVisible  = true;
        bool         m_bSentConfined = false;

        // The picture made, and what it was made from.
        CursorImage m_Built;
        Uint64      m_BuiltId      = 0;
        Uint32      m_BuiltHeight  = 0;
        float       m_BuiltSize    = 0.f;
        Vector2F    m_BuiltHotSpot = { 0.f, 0.f };
    };
}
