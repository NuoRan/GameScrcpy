# GameScrcpy.Theme: the values of the v4 design (mockups/v4/v4.css).
# Components must read every color, size and duration from here instead of hard-coding values.

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_library(gs_ui_theme STATIC)
qt_add_qml_module(gs_ui_theme
    URI GameScrcpy.Theme
    VERSION 1.0
    IMPORT_PATH "${QT_QML_OUTPUT_DIRECTORY}"
    SOURCES
        TypeFace.cpp
        TypeFace.h
    QML_FILES
        Theme.qml
        ColorTokens.qml
        Glass.qml
        HintGeometry.qml
        Motion.qml
        Radius.qml
        Size.qml
        Spacing.qml
        TextStyle.qml
        Typography.qml
)
target_link_libraries(gs_ui_theme PRIVATE Qt6::Gui)
gs_quiet_qmlcachegen_warnings(gs_ui_theme)
gs_apply_compiler_policy(gs_ui_theme)
