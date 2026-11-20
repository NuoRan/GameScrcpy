add_library(gs_codedebug STATIC
    include/gs/codedebug/Instrument.h
    include/gs/codedebug/Text.h
    src/Instrument.cpp
    src/Parser.cpp
    src/Scopes.cpp
    src/Scopes.h
    src/Syntax.h
    src/Text.cpp
)
add_library(gs::codedebug ALIAS gs_codedebug)

target_include_directories(gs_codedebug PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(gs_codedebug PUBLIC gs::tsstrip)
gs_apply_compiler_policy(gs_codedebug)
