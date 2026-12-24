#include "UI/Cursor/PointerWake.h"

#include "Input/InputManager.h"

namespace Opaax
{
    void PointerWake::Update(const InputManager& InInput, const bool bInHidden)
    {
        m_bHolding = false;
        for (Uint16 lIndex = KeyIndex(EKeyCode::Mouse_Left); lIndex <= KeyIndex(EKeyCode::Mouse_Button8); ++lIndex)
        {
            const EKeyCode lButton  = KeyFromIndex(lIndex);
            const bool     bPressed = InInput.WasPressedThisFrame(lButton);

            if (bInHidden && bPressed)
            {
                m_Held[lIndex] = true;
            }
            else if (!InInput.IsKeyDown(lButton) && !bPressed && !InInput.WasReleasedThisFrame(lButton))
            {
                m_Held[lIndex] = false;
            }
            m_bHolding = m_bHolding || m_Held[lIndex];
        }
    }
}
