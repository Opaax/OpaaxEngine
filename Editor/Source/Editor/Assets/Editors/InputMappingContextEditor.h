#pragma once

#include "Core/OpaaxTypes.h"
#include "Editor/Assets/Editors/InputMappingGroups.h"
#include "Editor/Assets/IAssetEditor.h"
#include "Input/InputManager.h"
#include "Input/Mapping/KeyCapture.h"

namespace Opaax
{
    class InputMappingContextAsset;
}

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // InputMappingContextEditor — the rebinding view of an input mapping context: one block per action,
    //   its keyboard and mouse keys then its gamepad's, a "+" on each, and the fields of the selected
    //   mapping. "+" listens for a key, or adds one from the list, or four that make a direction (WASD,
    //   the D-pad). The asset window records each change as an undo step.
    // =============================================================================
    class InputMappingContextEditor final : public IAssetEditor
    {
    public:
        explicit InputMappingContextEditor(EditorContext& InContext) : m_Context(InContext) {}

        //~Begin IAssetEditor interface
        void DrawContents(AssetDocument& InDocument) override;

        Vector2F GetDefaultSize() const override { return { 520.f, 600.f }; }
        //~End IAssetEditor interface

    private:
        /** Every property but the mappings (the priority). */
        void DrawHeader(InputMappingContextAsset& InAsset);

        /** Add / Remove / Up / Down, and a block per action. */
        void DrawMappingList(InputMappingContextAsset& InAsset);

        /** An action's keys on InDevice, with the "+" that adds one. */
        void DrawDeviceKeys(InputMappingContextAsset& InAsset, const InputMappingGroup& InGroup, EInputDevice InDevice);

        /** What "+" offers: listen, the ready-made directions, every key of the device. */
        void DrawAddMenu(const InputMappingGroup& InGroup, EInputDevice InDevice);

        /** The selected mapping's fields, in their declared order. */
        void DrawSelectedMapping(InputMappingContextAsset& InAsset);

        /** The key dropdown, bindable codes of the key's device only, and Listen. */
        void DrawKeyCombo(EKeyCode& InOutKey);

        /** Waits for a key like InLike (empty: any): for the selected mapping, or a new one of InAction. */
        void BeginListen(TOptional<EKeyCode> InLike, const OpaaxString& InAction, bool bInNew);

        /** "Press a key", while listening. */
        void DrawListen(InputMappingContextAsset& InAsset);

        EditorContext& m_Context;

        /** The selected row, or -1. */
        Int32 m_Selected = -1;

        // Added once the list is drawn: the blocks hold places in it.
        TDynArray<InputMappingEntry> m_ToAdd;

        // Listening: an input of its own, fed by the UI's backend, so the game hears nothing of it.
        InputManager m_ListenInput;
        KeyCapture   m_Capture;
        OpaaxString  m_ListenAction;
        bool         m_bListenNew  = false;
        bool         m_bOpenListen = false;
    };
}
