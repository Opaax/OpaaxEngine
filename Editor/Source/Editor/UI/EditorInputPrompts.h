#pragma once

#include "Core/OpaaxTypes.h"
#include "Editor/UI/UIPreviewDevice.h"
#include "Input/Mapping/InputContextContent.h"
#include "UI/Navigation/UINavigator.h"
#include "UI/Prompts/UIInputPrompts.h"

namespace Opaax
{
    class Config_Input;
    class IFileSystem;
    class IPaths;
    class ObjectClassRegistry;
    class ResourceManager;
}

namespace Opaax::Editor
{
    class EditorResourceEvents;
    struct ResourceMovedEvent;
    struct ResourceSavedEvent;

    // =============================================================================
    // EditorInputPrompts — the UI panel's prompts, with no game running: the device chosen in its
    //   toolbar, and the keys the project's mapping contexts give (every one under its Assets, a game
    //   picks its own in code). They are read when a canvas first shows, and again once one was saved or moved.
    // =============================================================================
    class EditorInputPrompts final : public IUIInputPrompts
    {
    public:
        /** What it reads, all outliving it. */
        struct Sources
        {
            ResourceManager&           Resources;
            const IPaths&              Paths;
            const IFileSystem&         FileSystem;
            const ObjectClassRegistry& Classes;
            Config_Input&              Config;
            EditorResourceEvents&      Events;
            FKeyLayoutName             Layout;
        };

        explicit EditorInputPrompts(Sources InSources);
        ~EditorInputPrompts() override;

        EditorInputPrompts(const EditorInputPrompts&)            = delete;
        EditorInputPrompts& operator=(const EditorInputPrompts&) = delete;

        EUIPreviewDevice GetDevice() const noexcept { return m_Device; }
        void             SetDevice(EUIPreviewDevice InDevice) noexcept;

        //~Begin IUIInputPrompts interface
        TOptional<InputPrompt> FindPrompt(OpaaxStringID InAction) const override;
        OpaaxString            GetIconSetPath() const override;
        Uint64                 GetRevision() override;
        //~End IUIInputPrompts interface

    private:
        void HandleResourceSaved(const ResourceSavedEvent& InEvent);
        void HandleResourceMoved(const ResourceMovedEvent& InEvent);
        void HandleConfigChanged() noexcept { m_bStale = true; }

        /** Reads the menus' context and every context of the project. */
        void ReadContexts();

        Sources          m_Sources;
        EUIPreviewDevice m_Device = EUIPreviewDevice::KeyboardMouse;

        /** The menus' keys, exchanged on a Switch gamepad as in the game. */
        UINavigator                    m_Navigator;
        TDynArray<InputContextContent> m_Contexts;

        bool   m_bStale   = true;   // the contexts are read at the next GetRevision
        Uint64 m_Revision = 0;
    };
}
