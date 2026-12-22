# =============================================================================
# The licences an exported game carries for the engine's part of it (Docs/Packaging.md): the font and the
# libraries compiled into the game whose licence asks for its text in every copy.
#
#   One line each: <file name in the export's Licenses/Engine>|<source, relative to the Engine folder>
#
# A source is the library's own licence file when it has one, else a text in Engine/Licenses. Read by the
# install rules (OpaaxGame.cmake) and by the check of an export (CheckShippedGame.cmake).
# =============================================================================
set(OPAAX_ENGINE_NOTICES
    "Roboto-OFL.txt|Assets/Fonts/Roboto/OFL.txt"
    "Box2D.txt|Vendors/box2d/LICENSE"
    "Box2D-qsort.txt|Licenses/Box2D-qsort.txt"
    "EnTT.txt|Vendors/Entt/entt/LICENSE"
    "FXAA.txt|Licenses/FXAA.txt"
    "glad.txt|Licenses/glad.txt"
    "glm.txt|Vendors/glm/copying.txt"
    "nlohmann-json.txt|Licenses/nlohmann-json.txt"
    "spdlog.txt|Vendors/spdlog/LICENSE")
