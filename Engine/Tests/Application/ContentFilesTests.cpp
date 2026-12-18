// Suite: IContentFiles and ContentIO — the files a game ships are read through one app service. Read from
// the disk, they are FileIO's answers; and every loader of the engine asks the service, never the disk: a
// spy in its place is asked for the loader's path, and what it holds in memory loads.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Application/OpaaxApplication.h"
#include "Application/Services/ContentIO.h"
#include "Application/Services/IContentFiles.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/IProjectManager.h"
#include "Audio/AudioClip.h"
#include "Core/Hash/OpaaxHash.h"
#include "Core/IO/FileIO.h"
#include "Core/Templates/TypeTraits.h"
#include "Engine/Config/TConfig.h"
#include "Object/ObjectClassRegistry.h"
#include "Renderer/Materials/SpriteShader.h"
#include "Renderer/Text/FontFace.h"
#include "Renderer/Textures/Texture2D.h"
#include "Resources/Asset/AssetFile.h"
#include "Resources/ResourceManager.h"   // before BinaryResource (completes LoadContext)
#include "Resources/BinaryResource.hpp"
#include "UI/Cursor/UICursor.h"
#include "UI/UICanvasAsset.h"
#include "UI/UICanvasFile.h"
#include "World/Prefab/PrefabFile.h"
#include "World/Serialization/LevelFile.h"
#include "World/Serialization/MapFile.h"

using namespace Opaax;

namespace
{
    /** Content held in memory by path, which notes what it is asked for. */
    class SpyContentFiles final : public IContentFiles
    {
    public:
        TUnorderedMap<OpaaxString, OpaaxString> Files;
        mutable TDynArray<OpaaxString>          Asked;

        bool ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const override
        {
            Asked.push_back(InAbsPath);
            const auto lIt = Files.find(InAbsPath);
            if (lIt == Files.end()) { return false; }

            const Uint8* lData = reinterpret_cast<const Uint8*>(lIt->second.CStr());
            OutBytes.assign(lData, lData + lIt->second.GetLength());
            return true;
        }

        OpaaxString ReadAllText(const OpaaxString& InAbsPath) const override
        {
            Asked.push_back(InAbsPath);
            const auto lIt = Files.find(InAbsPath);
            return lIt != Files.end() ? lIt->second : OpaaxString();
        }

        bool IsFile(const OpaaxString& InAbsPath) const override { return Files.contains(InAbsPath); }
    };

    /** The app's content replaced by a spy for one test case. */
    struct SpyContent
    {
        SpyContentFiles& Spy;

        SpyContent()
            : Spy(static_cast<SpyContentFiles&>(
                  OpaaxApplication::GetServices().Provide<IContentFiles, SpyContentFiles>())) {}
        ~SpyContent() { OpaaxApplication::GetServices().ShutdownAll(); }

        /** True when InPath was the one file asked for since the last call. */
        bool AskedOnly(const OpaaxString& InPath)
        {
            const bool bOnly = Spy.Asked.size() == 1 && Spy.Asked[0] == InPath;
            Spy.Asked.clear();
            return bOnly;
        }
    };

    struct SpyConfigData
    {
        int Value = 5;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(SpyConfigData, Value)
        OPAAX_PROPERTIES(SpyConfigData, OPAAX_PROP(Value))
    };

    DECLARE_T_CONFIG(ContentSpy, SpyConfigData)

    /** The paths of a project that is not on the disk. */
    Paths NowherePaths()
    {
        return Paths(ResolveProjectLayout("W:/nowhere/Game.exe", OpaaxString(), OpaaxString(), OpaaxString()));
    }
}

TEST_SUITE("ContentFiles")
{
    TEST_CASE("from the disk: FileIO's answers, with the app's service and without one")
    {
        const TestTempDir lDir("ContentLoose");
        const OpaaxString lText  = lDir.Sub("Text.txt");
        const OpaaxString lEmpty = lDir.Sub("Empty.txt");
        const OpaaxString lGone  = lDir.Sub("Gone.txt");
        REQUIRE(FileIO::WriteAllText(lText, OpaaxString("one\r\ntwo\n")));
        REQUIRE(FileIO::WriteAllText(lEmpty, OpaaxString()));

        const ContentFiles   lFiles;
        const IContentFiles* lSources[] = { &lFiles, &IContentFiles::Null() };
        for (const IContentFiles* lSource : lSources)
        {
            CHECK(lSource->IsFile(lText));
            CHECK(lSource->IsFile(lEmpty));
            CHECK_FALSE(lSource->IsFile(lGone));
            CHECK_FALSE(lSource->IsFile(lDir.Path()));   // a folder

            // Text has LF line ends, bytes are as they are.
            CHECK(lSource->ReadAllText(lText) == "one\ntwo\n");
            TDynArray<Uint8> lBytes;
            CHECK(lSource->ReadAllBytes(lText, lBytes));
            CHECK(lBytes.size() == 9);

            CHECK(lSource->ReadAllText(lEmpty).IsEmpty());
            CHECK(lSource->ReadAllText(lGone).IsEmpty());
            CHECK_FALSE(lSource->ReadAllBytes(lGone, lBytes));
            CHECK(lBytes.size() == 9);                   // untouched by the failure
            CHECK(lSource->ReadAllBytes(lEmpty, lBytes));
            CHECK(lBytes.empty());
        }
    }

    TEST_CASE("every loader asks the content service for its file")
    {
        SpyContent        lContent;
        const Paths       lPaths = NowherePaths();
        const OpaaxString lPath  = "W:/nowhere/File.any";

        const ObjectClassRegistry lClasses;
        LevelData                 lLevel;
        MapData                   lMap;
        PrefabData                lPrefab;
        AssetFile::Contents       lAsset;
        UICanvasFile::UICanvasDoc lCanvas;

        CHECK_FALSE(LevelFile::Load(lPath, lLevel));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(MapFile::Load(lPath, lMap));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(PrefabFile::Load(lPath, lPrefab));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(AssetFile::Load(lPath, lAsset));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(UICanvasFile::Load(lPath, lClasses, lCanvas));
        CHECK(lContent.AskedOnly(lPath));

        CHECK_FALSE(UICanvasAsset().LoadSource(lPath.CStr()));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(Texture2D().LoadSource(lPath.CStr()));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(FontFace().LoadSource(lPath.CStr()));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(AudioClip().LoadSource(lPath.CStr()));
        CHECK(lContent.AskedOnly(lPath));
        CHECK_FALSE(SpriteShader().LoadSource(lPath.CStr()));
        CHECK(lContent.AskedOnly(lPath));

        UICursor lCursor;
        lCursor.Image.Path = "Cursor.any";
        CHECK(lCursor.GetPixels(lPaths) == nullptr);
        CHECK(lContent.AskedOnly(lPaths.AssetToAbsolute("Cursor.any")));

        ResourceManager         lManager;
        ResourceDependencyGraph lDeps;
        LoadContext             lCtx(lManager, lDeps);
        CHECK_FALSE(BinaryResource::Load(lPath.CStr(), lCtx).has_value());
        CHECK(lContent.AskedOnly(lPath));

        Config_ContentSpy lConfig;
        CHECK(lConfig.Load(lPath));   // missing: the defaults
        CHECK(lContent.AskedOnly(lPath));

        const ProjectManager lProject(lPaths);
        CHECK(lContent.AskedOnly(lPaths.ProjectFile()));
    }

    TEST_CASE("what the service holds loads, with no file on the disk")
    {
        SpyContent        lContent;
        const Paths       lPaths  = NowherePaths();
        const OpaaxString lConfigPath = "W:/nowhere/ContentSpy.config";

        lContent.Spy.Files[lPaths.ProjectFile()] = R"({ "name": "Nowhere", "startupLevel": "Levels/A.opaaxlevel" })";
        lContent.Spy.Files[lConfigPath]          = R"({ "Value": 7 })";

        CHECK(ProjectManager(lPaths).StartupLevel() == "Levels/A.opaaxlevel");

        Config_ContentSpy lConfig;
        REQUIRE(lConfig.Load(lConfigPath));
        CHECK(lConfig.GetData().Value == 7);

        CHECK(ContentIO::IsFile(lConfigPath));
        CHECK_FALSE(ContentIO::IsFile("W:/nowhere/Other.config"));
    }
}
