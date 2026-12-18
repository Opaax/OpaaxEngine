# =============================================================================
# OpaaxPak — makes, lists, checks and extracts the pak of a shipped game (Docs/Packaging.md). A ship
# build runs it for each game; the other presets build it too, to open a pak by hand.
# =============================================================================
add_executable(OpaaxPak OpaaxPak.cpp)
opaax_configure_target(OpaaxPak)

# Not the whole engine: only the files it uses.
target_link_libraries(OpaaxPak PRIVATE OpaaxEngineLib)
