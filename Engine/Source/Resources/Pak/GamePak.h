#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Pak/PakWriter.h"
#include "Core/String/OpaaxString.hpp"

// =============================================================================
// GamePak — what the pak of a shipped game holds, and where: the project's folder under "Project/" (its
//   .opaaxproj, Assets/, Configs/) and the engine's under "Engine/" (Assets/). Made by the OpaaxPak tool
//   when the game is built for shipping (Docs/Packaging.md).
// =============================================================================
namespace Opaax::GamePak
{
    /** The pak's name, in the shipped project's folder. */
    inline constexpr const char* FILE_NAME = "Game.pak";

    inline constexpr const char* PROJECT_FOLDER = "Project";
    inline constexpr const char* ENGINE_FOLDER  = "Engine";

    /**
     * Reads every file a game ships. Files whose name starts with a dot are left out.
     * @param InProjectDir The game's folder, holding its .opaaxproj
     * @param InEngineAssetsDir The engine's Assets folder
     * @param InSkipped Files left out, from the project's folder ("Configs/EditorImgui.config")
     * @param OutError Why it failed: no project, a file that cannot be read, configs of an older engine,
     *   which a shipped game does not upgrade
     */
    bool CollectFiles(const OpaaxString& InProjectDir, const OpaaxString& InEngineAssetsDir,
                      const TDynArray<OpaaxString>& InSkipped, TDynArray<Pak::SourceFile>& OutFiles,
                      OpaaxString& OutError);
}
