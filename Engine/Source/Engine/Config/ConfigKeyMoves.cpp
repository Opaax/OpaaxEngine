#include "Engine/Config/ConfigKeyMoves.h"

#include <nlohmann/json.hpp>

#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/Log/Logger.h"
#include "Core/String/OpaaxPathString.h"

namespace Opaax::ConfigKeyMoves
{
    namespace
    {
        inline constexpr LogCategory LogConfigKeyMoves{"Config"};

        struct KeyMove
        {
            const char* FromConfig;
            const char* FromGroup;
            const char* FromKey;
            const char* ToConfig;
            const char* ToKey;     // at the top of the new config
        };

        constexpr KeyMove MOVES[] = {
            { "Engine", "Render", "Backend",        "Renderer", "Backend" },
            { "Engine", "Render", "bInterpolation", "Renderer", "bInterpolation" },
            { "Engine", "Window", "bVSync",         "Renderer", "bVSync" },
        };

        /** The configs a move reads or writes, each once, in the order first named. */
        TDynArray<const char*> ConfigsMoved()
        {
            TDynArray<const char*> lNames;
            const auto lAdd = [&lNames](const char* InName)
            {
                for (const char* lName : lNames)
                {
                    if (OpaaxString(lName) == OpaaxString(InName))
                    {
                        return;
                    }
                }
                lNames.push_back(InName);
            };

            for (const KeyMove& lMove : MOVES)
            {
                lAdd(lMove.FromConfig);
                lAdd(lMove.ToConfig);
            }
            return lNames;
        }

        OpaaxString FileOf(const OpaaxString& InConfigsDir, const char* InConfig)
        {
            return PathString::Join(InConfigsDir, OpaaxString(InConfig) + ".config");
        }

        /**
         * The files a move touches, as one object of configs, as a player's settings hold them.
         * @return False when there is no folder, or a file does not read: its config reports it when it loads
         */
        bool ReadFiles(const OpaaxString& InConfigsDir, nlohmann::json& OutConfigs)
        {
            if (InConfigsDir.IsEmpty())
            {
                return false;
            }

            OutConfigs = nlohmann::json::object();
            for (const char* lName : ConfigsMoved())
            {
                const OpaaxString lPath = FileOf(InConfigsDir, lName);
                if (!FileSystem::Exists(lPath))
                {
                    continue;
                }

                nlohmann::json lData = nlohmann::json::parse(FileIO::ReadAllText(lPath).CStr(), nullptr, false);
                if (lData.is_discarded() || !lData.is_object())
                {
                    return false;
                }
                OutConfigs[lName] = Move(lData);
            }
            return true;
        }
    }

    Uint32 Apply(nlohmann::json& InOutConfigs)
    {
        if (!InOutConfigs.is_object())
        {
            return 0;
        }

        Uint32 lMoved = 0;
        for (const KeyMove& lMove : MOVES)
        {
            const auto lFrom = InOutConfigs.find(lMove.FromConfig);
            if (lFrom == InOutConfigs.end() || !lFrom->is_object())
            {
                continue;
            }

            const auto lGroup = lFrom->find(lMove.FromGroup);
            if (lGroup == lFrom->end() || !lGroup->is_object())
            {
                continue;
            }

            const auto lValue = lGroup->find(lMove.FromKey);
            if (lValue == lGroup->end())
            {
                continue;
            }

            // What the new config already holds wins: it was set where the value lives now.
            nlohmann::json& lTo = InOutConfigs[lMove.ToConfig];
            if (!lTo.is_object())
            {
                lTo = nlohmann::json::object();
            }
            if (!lTo.contains(lMove.ToKey))
            {
                lTo[lMove.ToKey] = *lValue;
            }

            lGroup->erase(lValue);
            if (lGroup->empty())
            {
                lFrom->erase(lGroup);
            }
            ++lMoved;
        }

        // A config left with nothing to say is removed, as one never written.
        for (const KeyMove& lMove : MOVES)
        {
            const auto lFrom = InOutConfigs.find(lMove.FromConfig);
            if (lFrom != InOutConfigs.end() && lFrom->is_object() && lFrom->empty())
            {
                InOutConfigs.erase(lFrom);
            }
        }
        return lMoved;
    }

    Uint32 UpgradeFiles(const OpaaxString& InConfigsDir)
    {
        nlohmann::json lConfigs;
        if (!ReadFiles(InConfigsDir, lConfigs))
        {
            return 0;
        }

        const nlohmann::json lBefore = lConfigs;
        const Uint32         lMoved  = Apply(lConfigs);
        if (lMoved == 0)
        {
            return 0;
        }

        // The new configs first: a write that fails after them leaves a value in both, never in none.
        TDynArray<const char*> lNames = ConfigsMoved();
        for (auto lIt = lNames.rbegin(); lIt != lNames.rend(); ++lIt)
        {
            const char* lName = *lIt;
            const auto lNow = lConfigs.find(lName);
            const nlohmann::json lText = lNow != lConfigs.end() ? *lNow : nlohmann::json::object();
            const auto lWas = lBefore.find(lName);
            if (lWas != lBefore.end() && *lWas == lText)
            {
                continue;
            }

            const OpaaxString lPath = FileOf(InConfigsDir, lName);
            if (!FileIO::WriteAllTextAtomic(lPath, OpaaxString(lText.dump(4).c_str())))
            {
                OPAAX_LOG(LogConfigKeyMoves, Error, "'{}' could not be written: its moved values stay where they were",
                          lPath.CStr());
                return 0;
            }
        }

        OPAAX_LOG(LogConfigKeyMoves, Info, "{} value(s) moved from Engine.config to Renderer.config (Backend, "
                  "bInterpolation, bVSync) in '{}'", lMoved, InConfigsDir.CStr());
        return lMoved;
    }

    Uint32 FindMoves(const OpaaxString& InConfigsDir)
    {
        nlohmann::json lConfigs;
        return ReadFiles(InConfigsDir, lConfigs) ? Apply(lConfigs) : 0;
    }
}
