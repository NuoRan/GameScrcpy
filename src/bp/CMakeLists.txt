add_library(gs_bp STATIC
    include/gs/bp/Api.h
    include/gs/bp/Asset.h
    include/gs/bp/Blueprint.h
    include/gs/bp/Compile.h
    include/gs/bp/Context.h
    include/gs/bp/Literals.h
    include/gs/bp/Nodes.h
    include/gs/bp/References.h
    include/gs/bp/Rules.h
    include/gs/bp/Types.h
    src/Api.cpp
    src/Asset.cpp
    src/Blueprint.cpp
    src/Catalog.cpp
    src/CodeEvents.cpp
    src/CodeOverride.cpp
    src/Compile.cpp
    src/CompileNode.cpp
    src/CompileShared.h
    src/CodeTypes.cpp
    src/CodeTypes.h
    src/Context.cpp
    src/Edit.cpp
    src/FamCollections.cpp
    src/FamCompare.cpp
    src/FamDelegates.cpp
    src/FamFlow.cpp
    src/FamMake.cpp
    src/FamMath.cpp
    src/FamObjects.cpp
    src/FamPoints.cpp
    src/FamText.cpp
    src/FamTime.cpp
    src/FamTimers.cpp
    src/FamValid.cpp
    src/Families.cpp
    src/Families.h
    src/Interface.cpp
    src/JsDoc.h
    src/Literals.cpp
    src/Macro.cpp
    src/MacroShared.h
    src/Members.cpp
    src/Nodes.cpp
    src/References.cpp
    src/Rules.cpp
    src/Timeline.cpp
    src/TimelineCompile.cpp
    src/TimelineShared.h
    src/Types.cpp
    src/View.cpp
)
add_library(gs::bp ALIAS gs_bp)

target_include_directories(gs_bp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(gs_bp PUBLIC gs::nlohmann_json PRIVATE gs::base gs::input gs::tsstrip)
gs_apply_compiler_policy(gs_bp)
