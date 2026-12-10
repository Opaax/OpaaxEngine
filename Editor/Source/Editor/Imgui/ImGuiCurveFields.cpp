// The curve and gradient fields of ImGuiEditorWidgets: a picture whose keys are dragged, added by a double
// click and removed by a right click, and the selected key's values below it.
#include "Editor/Imgui/ImGuiEditorWidgets.h"

#include <imgui.h>

#include "Core/Color/ColorGradient.h"
#include "Core/Maths/FloatCurve.h"
#include "Editor/Properties/CurveEditing.h"

namespace Opaax::Editor
{
    namespace
    {
        constexpr float  CURVE_HEIGHT    = 110.f;
        constexpr float  GRADIENT_HEIGHT = 24.f;
        constexpr float  MARKER_HEIGHT   = 12.f;
        constexpr float  GRAB_RADIUS     = 8.f;
        constexpr Uint32 SEGMENTS        = 96;

        /** What the mouse does over a picture this frame. */
        struct PictureInput
        {
            ImVec2 Min;
            ImVec2 Size;
            bool   bPressed  = false;   // the left button went down on it
            bool   bDragging = false;   // held since
            bool   bDouble   = false;
            bool   bRight    = false;
            float  Time      = 0.f;     // under the mouse
        };

        /** The area of a picture: one item, held for a whole drag, so that a drag is one undo step. */
        PictureInput BeginPicture(const float InHeight)
        {
            PictureInput lInput;
            lInput.Min  = ImGui::GetCursorScreenPos();
            lInput.Size = ImVec2(Maths::Max(ImGui::CalcItemWidth(), 60.f), InHeight);
            ImGui::InvisibleButton("##Picture", lInput.Size);

            const bool bHovered = ImGui::IsItemHovered();
            lInput.bPressed  = ImGui::IsItemActivated();
            lInput.bDragging = ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.f);
            lInput.bDouble   = bHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
            lInput.bRight    = bHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
            lInput.Time      = (ImGui::GetIO().MousePos.x - lInput.Min.x) / lInput.Size.x;
            return lInput;
        }

        /**
         * The clicks and the drag common to both fields.
         * @param InPositionOf Where a key is on screen
         * @param InOutSelected The selected key, -1 for none
         */
        template<typename TCurve, typename TPositionOf>
        bool EditKeys(TCurve& InOutCurve, const PictureInput& InInput, const TPositionOf& InPositionOf, int& InOutSelected)
        {
            const ImVec2 lMouse   = ImGui::GetIO().MousePos;
            int          lNearest = -1;
            float        lBest    = GRAB_RADIUS * GRAB_RADIUS;
            for (int i = 0; i < static_cast<int>(InOutCurve.Keys.size()); ++i)
            {
                const ImVec2 lAt   = InPositionOf(InOutCurve.Keys[i]);
                const float  lAway = (lAt.x - lMouse.x) * (lAt.x - lMouse.x) + (lAt.y - lMouse.y) * (lAt.y - lMouse.y);
                if (lAway <= lBest) { lBest = lAway; lNearest = i; }
            }

            if (InInput.bRight && lNearest >= 0)
            {
                InOutSelected = -1;
                return CurveEditing::RemoveKey(InOutCurve, lNearest);
            }

            if (InInput.bDouble && lNearest < 0)
            {
                InOutSelected = CurveEditing::AddKey(InOutCurve, InInput.Time);
                return true;
            }

            if (InInput.bPressed) { InOutSelected = lNearest; }

            if (InInput.bDragging && InOutSelected >= 0 && InOutSelected < static_cast<int>(InOutCurve.Keys.size()))
            {
                CurveEditing::MoveKey(InOutCurve, InOutSelected, InInput.Time);
                return true;
            }
            return false;
        }

        bool EaseCombo(EEase& InOutEase)
        {
            bool bChanged = false;
            if (ImGui::BeginCombo("Ease", ToString(InOutEase)))
            {
                for (const EEase lEase : TEnumValues<EEase>::Values)
                {
                    if (ImGui::Selectable(ToString(lEase), lEase == InOutEase)) { InOutEase = lEase; bChanged = true; }
                }
                ImGui::EndCombo();
            }
            if (ImGui::IsItemHovered()) { ImGui::SetTooltip("The way to the next key."); }
            return bChanged;
        }

        template<typename TCurve>
        bool TimeDrag(TCurve& InOutCurve, const int InKey)
        {
            float lTime = InOutCurve.Keys[InKey].Time;
            if (!ImGui::DragFloat("Time", &lTime, 0.005f, 0.f, 1.f)) { return false; }

            CurveEditing::MoveKey(InOutCurve, InKey, lTime);
            return true;
        }

        /**
         * The selected key's index, kept by ImGui for the field being drawn. Copied, then written back with
         * KeepSelectedKey: a reference into its storage is lost when another value is added to it.
         */
        int SelectedKey(const Uint64 InCount)
        {
            const int lSelected = ImGui::GetStateStorage()->GetInt(ImGui::GetID("Selected"), -1);
            return lSelected < static_cast<int>(InCount) ? lSelected : -1;
        }

        void KeepSelectedKey(const int InSelected)
        {
            ImGui::GetStateStorage()->SetInt(ImGui::GetID("Selected"), InSelected);
        }

        void KeysHint()
        {
            ImGui::TextDisabled("Drag a key, double-click to add, right-click to remove.");
        }

        ImU32 ToColor(const Vector4F& InColor)
        {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(InColor.r, InColor.g, InColor.b, InColor.a));
        }
    }

    bool ImGuiEditorWidgets::CurveField(const char* InLabel, FloatCurve& InOutCurve)
    {
        ImGui::PushID(InLabel);
        ImGui::TextUnformatted(InLabel);

        int                lSelected = SelectedKey(InOutCurve.Keys.size());
        const PictureInput lInput    = BeginPicture(CURVE_HEIGHT);

        // Held during a drag: the picture must not rescale under the key being moved.
        ImGuiStorage* const      lStorage = ImGui::GetStateStorage();
        CurveEditing::ValueRange lRange   = CurveEditing::MeasureRange(InOutCurve);
        if (ImGui::IsItemActive() && !lInput.bPressed)
        {
            lRange.Min = lStorage->GetFloat(ImGui::GetID("RangeMin"), lRange.Min);
            lRange.Max = lStorage->GetFloat(ImGui::GetID("RangeMax"), lRange.Max);
        }
        lStorage->SetFloat(ImGui::GetID("RangeMin"), lRange.Min);
        lStorage->SetFloat(ImGui::GetID("RangeMax"), lRange.Max);

        const ImVec2 lMax(lInput.Min.x + lInput.Size.x, lInput.Min.y + lInput.Size.y);
        const auto   lToScreen = [&](const float InTime, const float InValue)
        {
            return ImVec2(lInput.Min.x + InTime * lInput.Size.x,
                          lMax.y - (InValue - lRange.Min) / (lRange.Max - lRange.Min) * lInput.Size.y);
        };
        const auto lPositionOf = [&](const FloatCurveKey& InKey) { return lToScreen(InKey.Time, InKey.Value); };

        bool bChanged = EditKeys(InOutCurve, lInput, lPositionOf, lSelected);
        if (bChanged && lInput.bDragging && lSelected >= 0)
        {
            const float lUp = (lMax.y - ImGui::GetIO().MousePos.y) / lInput.Size.y;
            InOutCurve.Keys[lSelected].Value = lRange.Min + Maths::Clamp(lUp, 0.f, 1.f) * (lRange.Max - lRange.Min);
        }

        ImDrawList* const lDraw = ImGui::GetWindowDrawList();
        lDraw->AddRectFilled(lInput.Min, lMax, ImGui::GetColorU32(ImGuiCol_FrameBg), 3.f);
        lDraw->PushClipRect(lInput.Min, lMax, true);
        for (const float lLine : { 0.f, 1.f })
        {
            const ImVec2 lAt = lToScreen(0.f, lLine);
            lDraw->AddLine(lAt, ImVec2(lMax.x, lAt.y), ImGui::GetColorU32(ImGuiCol_Border));
            lDraw->AddText(ImVec2(lAt.x + 3.f, lAt.y - ImGui::GetTextLineHeight()), ImGui::GetColorU32(ImGuiCol_TextDisabled),
                           lLine > 0.f ? "1" : "0");
        }

        ImVec2 lPrevious = lToScreen(0.f, InOutCurve.Evaluate(0.f));
        for (Uint32 i = 1; i <= SEGMENTS; ++i)
        {
            const float  lTime = static_cast<float>(i) / static_cast<float>(SEGMENTS);
            const ImVec2 lNext = lToScreen(lTime, InOutCurve.Evaluate(lTime));
            lDraw->AddLine(lPrevious, lNext, ImGui::GetColorU32(ImGuiCol_PlotLines), 2.f);
            lPrevious = lNext;
        }
        lDraw->PopClipRect();

        for (int i = 0; i < static_cast<int>(InOutCurve.Keys.size()); ++i)
        {
            lDraw->AddCircleFilled(lPositionOf(InOutCurve.Keys[i]), 4.5f,
                                   ImGui::GetColorU32(i == lSelected ? ImGuiCol_CheckMark : ImGuiCol_Text));
        }

        if (lSelected >= 0)
        {
            bChanged |= TimeDrag(InOutCurve, lSelected);
            bChanged |= ImGui::DragFloat("Value", &InOutCurve.Keys[lSelected].Value, 0.01f);
            bChanged |= EaseCombo(InOutCurve.Keys[lSelected].Ease);
        }
        else
        {
            KeysHint();
        }

        KeepSelectedKey(lSelected);
        ImGui::PopID();
        return bChanged;
    }

    bool ImGuiEditorWidgets::GradientField(const char* InLabel, ColorGradient& InOutGradient)
    {
        ImGui::PushID(InLabel);
        ImGui::TextUnformatted(InLabel);

        int                lSelected = SelectedKey(InOutGradient.Keys.size());
        const PictureInput lInput    = BeginPicture(GRADIENT_HEIGHT + MARKER_HEIGHT);

        // The markers hang under the colours; a key is grabbed anywhere on its column.
        const float lBottom     = lInput.Min.y + GRADIENT_HEIGHT;
        const float lMouseY     = ImGui::GetIO().MousePos.y;
        const auto  lPositionOf = [&](const ColorGradientKey& InKey)
        {
            return ImVec2(lInput.Min.x + InKey.Time * lInput.Size.x, lMouseY);
        };

        bool bChanged = EditKeys(InOutGradient, lInput, lPositionOf, lSelected);

        // A checker shows through where the colour is transparent.
        ImDrawList* const lDraw = ImGui::GetWindowDrawList();
        const float       lCell = GRADIENT_HEIGHT * 0.5f;
        for (Uint32 lRow = 0; lRow < 2; ++lRow)
        {
            for (float lX = 0.f; lX < lInput.Size.x; lX += lCell)
            {
                const bool bLight = ((static_cast<Uint32>(lX / lCell) + lRow) % 2) == 0;
                lDraw->AddRectFilled(ImVec2(lInput.Min.x + lX, lInput.Min.y + static_cast<float>(lRow) * lCell),
                                     ImVec2(lInput.Min.x + Maths::Min(lX + lCell, lInput.Size.x),
                                            lInput.Min.y + static_cast<float>(lRow + 1) * lCell),
                                     bLight ? IM_COL32(110, 110, 110, 255) : IM_COL32(70, 70, 70, 255));
            }
        }

        for (Uint32 i = 0; i < SEGMENTS; ++i)
        {
            const float lFrom  = static_cast<float>(i) / static_cast<float>(SEGMENTS);
            const float lTo    = static_cast<float>(i + 1) / static_cast<float>(SEGMENTS);
            const ImU32 lLeft  = ToColor(InOutGradient.Evaluate(lFrom));
            const ImU32 lRight = ToColor(InOutGradient.Evaluate(lTo));
            lDraw->AddRectFilledMultiColor(ImVec2(lInput.Min.x + lFrom * lInput.Size.x, lInput.Min.y),
                                           ImVec2(lInput.Min.x + lTo * lInput.Size.x, lBottom), lLeft, lRight, lRight, lLeft);
        }

        for (int i = 0; i < static_cast<int>(InOutGradient.Keys.size()); ++i)
        {
            const float lX = lInput.Min.x + InOutGradient.Keys[i].Time * lInput.Size.x;
            lDraw->AddTriangleFilled(ImVec2(lX, lBottom), ImVec2(lX + 5.f, lBottom + MARKER_HEIGHT - 2.f),
                                     ImVec2(lX - 5.f, lBottom + MARKER_HEIGHT - 2.f),
                                     ImGui::GetColorU32(i == lSelected ? ImGuiCol_CheckMark : ImGuiCol_Text));
        }

        if (lSelected >= 0)
        {
            ColorGradientKey& lKey = InOutGradient.Keys[lSelected];
            bChanged |= ImGui::ColorEdit4("Color", &lKey.Value.x);
            bChanged |= TimeDrag(InOutGradient, lSelected);
            bChanged |= EaseCombo(lKey.Ease);
        }
        else
        {
            KeysHint();
        }

        KeepSelectedKey(lSelected);
        ImGui::PopID();
        return bChanged;
    }
}
