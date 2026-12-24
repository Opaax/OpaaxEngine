#pragma once

#include "Core/OpaaxTypes.h"
#include "Input/Assets/InputMappingContextAsset.h"
#include "Input/Device/InputDevice.h"

namespace Opaax::Editor
{
    // =============================================================================
    // InputMappingGroups — a mapping context seen by action: the asset keeps a plain list of mappings,
    //   the window shows each action with its keyboard and its gamepad keys. Pure, header-only
    //   functions so tests can check them.
    // =============================================================================
    struct InputMappingGroup
    {
        /** The action's asset path; empty for the mappings that have none yet. */
        OpaaxString Action;

        /** Places in the asset's list, in its order. */
        TDynArray<Uint32> KeyboardMouse;
        TDynArray<Uint32> Gamepad;

        TDynArray<Uint32>&       On(const EInputDevice InDevice)       { return InDevice == EInputDevice::Gamepad ? Gamepad : KeyboardMouse; }
        const TDynArray<Uint32>& On(const EInputDevice InDevice) const { return InDevice == EInputDevice::Gamepad ? Gamepad : KeyboardMouse; }
    };

    /** InMappings by action, each action where it first appears. */
    inline TDynArray<InputMappingGroup> GroupMappings(const TDynArray<InputMappingEntry>& InMappings)
    {
        TDynArray<InputMappingGroup> lGroups;
        for (Uint32 lIndex = 0; lIndex < InMappings.size(); ++lIndex)
        {
            const InputMappingEntry& lEntry = InMappings[lIndex];

            InputMappingGroup* lGroup = nullptr;
            for (InputMappingGroup& lCandidate : lGroups)
            {
                if (lCandidate.Action == lEntry.Action.Path) { lGroup = &lCandidate; }
            }
            if (lGroup == nullptr)
            {
                lGroup         = &lGroups.emplace_back();
                lGroup->Action = lEntry.Action.Path;
            }
            lGroup->On(DeviceOf(lEntry.Key)).push_back(lIndex);
        }
        return lGroups;
    }

    /**
     * Puts InNew (mappings of one action, on one device) after the action's last one on that device, else
     * after its last one, else at the end.
     * @return Where the first one is
     */
    inline Uint32 InsertMappings(TDynArray<InputMappingEntry>& InOutMappings, const TDynArray<InputMappingEntry>& InNew)
    {
        if (InNew.empty())
        {
            return static_cast<Uint32>(InOutMappings.size());
        }

        Uint32 lAfterAction = static_cast<Uint32>(InOutMappings.size());
        Uint32 lAfterDevice = lAfterAction;
        bool   bOnDevice    = false;
        for (Uint32 lIndex = 0; lIndex < InOutMappings.size(); ++lIndex)
        {
            if (InOutMappings[lIndex].Action.Path != InNew[0].Action.Path)
            {
                continue;
            }
            lAfterAction = lIndex + 1;
            if (DeviceOf(InOutMappings[lIndex].Key) == DeviceOf(InNew[0].Key))
            {
                lAfterDevice = lIndex + 1;
                bOnDevice    = true;
            }
        }

        const Uint32 lPlace = bOnDevice ? lAfterDevice : lAfterAction;
        InOutMappings.insert(InOutMappings.begin() + lPlace, InNew.begin(), InNew.end());
        return lPlace;
    }

    /**
     * Swaps the mapping at InIndex with the one before (or after) it in its action, on its device: the
     * order a controls menu lists them in.
     * @return Where it is, InIndex when there is none that way
     */
    inline Uint32 MoveInGroup(TDynArray<InputMappingEntry>& InOutMappings, const Uint32 InIndex, const bool bInUp)
    {
        for (const InputMappingGroup& lGroup : GroupMappings(InOutMappings))
        {
            for (const EInputDevice lDevice : { EInputDevice::KeyboardMouse, EInputDevice::Gamepad })
            {
                const TDynArray<Uint32>& lPlaces = lGroup.On(lDevice);
                for (Uint32 lRow = 0; lRow < lPlaces.size(); ++lRow)
                {
                    if (lPlaces[lRow] != InIndex)
                    {
                        continue;
                    }
                    if (bInUp ? lRow == 0 : lRow + 1 == lPlaces.size())
                    {
                        return InIndex;
                    }
                    const Uint32 lOther = lPlaces[bInUp ? lRow - 1 : lRow + 1];
                    Swap(InOutMappings[InIndex], InOutMappings[lOther]);
                    return lOther;
                }
            }
        }
        return InIndex;
    }
}
