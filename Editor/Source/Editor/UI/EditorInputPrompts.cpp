#include "Editor/UI/EditorInputPrompts.h"

#include "Application/Services/IPaths.h"
#include "Core/Algo/Algo.h"
#include "Editor/Resources/EditorResourceEvents.h"
#include "Editor/Resources/ResourceScan.h"
#include "Input/Assets/InputActionAsset.h"
#include "Input/Assets/InputMappingContextAsset.h"
#include "Input/Config_Input.h"

namespace Opaax::Editor
{
    namespace
    {
        /** The asset paths of the mapping contexts in InFolder and under it. */
        void CollectContexts(const ResourceFolder& InFolder, const IPaths& InPaths, TDynArray<OpaaxString>& OutPaths)
        {
            for (const ResourceFile& lFile : InFolder.Files)
            {
                if (lFile.AssetClass == InputMappingContextAsset::StaticClass().GetName())
                {
                    OutPaths.push_back(InPaths.AbsoluteToAsset(lFile.AbsPath));
                }
            }
            for (const ResourceFolder& lFolder : InFolder.Folders)
            {
                CollectContexts(lFolder, InPaths, OutPaths);
            }
        }
    }

    EditorInputPrompts::EditorInputPrompts(Sources InSources)
        : m_Sources(Move(InSources))
    {
        m_Sources.Events.OnResourceSaved.AddMember(this, &EditorInputPrompts::HandleResourceSaved);
        m_Sources.Events.OnResourceMoved.AddMember(this, &EditorInputPrompts::HandleResourceMoved);
        m_Sources.Config.OnChanged().AddMember(this, &EditorInputPrompts::HandleConfigChanged);
    }

    EditorInputPrompts::~EditorInputPrompts()
    {
        m_Sources.Events.OnResourceSaved.RemoveAll(this);
        m_Sources.Events.OnResourceMoved.RemoveAll(this);
        m_Sources.Config.OnChanged().RemoveAll(this);
    }

    void EditorInputPrompts::SetDevice(const EUIPreviewDevice InDevice) noexcept
    {
        m_Device = InDevice;
        ++m_Revision;
    }

    // =============================================================================
    // IUIInputPrompts
    // =============================================================================

    TOptional<InputPrompt> EditorInputPrompts::FindPrompt(const OpaaxStringID InAction) const
    {
        const InputPromptDevice lDevice = ToPromptDevice(m_Device);
        if (const InputAction* const lMenu = m_Navigator.FindAction(InAction))
        {
            return MakeInputPrompt(*lMenu, m_Navigator.GetBindings(), lDevice, m_Sources.Layout);
        }

        // Which contexts the game uses is in its code: every one that has the action counts.
        const InputAction*         lAction = nullptr;
        TDynArray<InputKeyBinding> lBindings;
        for (const InputContextContent& lContext : m_Contexts)
        {
            const auto lFound = Algo::FindIf(lContext.Actions, [InAction](const InputAction& InOther) { return InOther.Name == InAction; });
            if (lFound != lContext.Actions.end())
            {
                lAction = lAction != nullptr ? lAction : &*lFound;
                lBindings.insert(lBindings.end(), lContext.Bindings.begin(), lContext.Bindings.end());
            }
        }
        return lAction != nullptr ? TOptional<InputPrompt>(MakeInputPrompt(*lAction, lBindings, lDevice, m_Sources.Layout)) : NullOpt;
    }

    OpaaxString EditorInputPrompts::GetIconSetPath() const
    {
        return m_Sources.Config.GetData().Icons.For(ToPromptDevice(m_Device)).Path;
    }

    Uint64 EditorInputPrompts::GetRevision()
    {
        if (m_bStale)
        {
            m_bStale = false;
            ReadContexts();
            ++m_Revision;
        }

        const bool bSwapped = m_Device == EUIPreviewDevice::Switch && m_Sources.Config.GetData().Navigation.bSwapOnSwitch;
        m_Navigator.SetFaceButtonsSwapped(bSwapped);
        return m_Revision;
    }

    // =============================================================================
    // The project's contexts
    // =============================================================================

    void EditorInputPrompts::HandleResourceSaved(const ResourceSavedEvent& InEvent)
    {
        m_bStale = m_bStale || InEvent.AssetClass == InputMappingContextAsset::StaticClass().GetName()
                            || InEvent.AssetClass == InputActionAsset::StaticClass().GetName();
    }

    void EditorInputPrompts::HandleResourceMoved(const ResourceMovedEvent&)
    {
        m_bStale = true;   // the paths of a moved folder's files are not told
    }

    void EditorInputPrompts::ReadContexts()
    {
        const TOptional<InputContextContent> lMenus = ReadContextContent(m_Sources.Resources, m_Sources.Paths,
                                                                         m_Sources.Config.GetData().Navigation.Context.Path);
        m_Navigator.SetContext(lMenus.has_value() ? *lMenus : InputContextContent{});

        ResourceRoot lRoot{ OPAAX_ID("Project"), m_Sources.Paths.AssetsDir() };
        ScanRoot(m_Sources.FileSystem, lRoot, &m_Sources.Classes);
        TDynArray<OpaaxString> lPaths;
        CollectContexts(lRoot.Tree, m_Sources.Paths, lPaths);

        m_Contexts.clear();
        for (const OpaaxString& lPath : lPaths)
        {
            if (TOptional<InputContextContent> lContent = ReadContextContent(m_Sources.Resources, m_Sources.Paths, lPath))
            {
                m_Contexts.push_back(Move(*lContent));
            }
        }
    }
}
