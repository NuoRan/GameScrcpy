# GameScrcpy.Icons: the line icons of the v4 design (ADR-0057, ADR-0160). IconPaths.js is generated
# by tools/gen_icons.py from v4/ICONS.js, keeping older names; CTest gs_icons_generated checks that it
# is up to date.

qt_add_library(gs_ui_icons STATIC)
qt_add_qml_module(gs_ui_icons
    URI GameScrcpy.Icons
    VERSION 1.0
    IMPORT_PATH "${QT_QML_OUTPUT_DIRECTORY}"
    QML_FILES
        Icon.qml
        IconPaths.js
)
gs_quiet_qmlcachegen_warnings(gs_ui_icons)
gs_apply_compiler_policy(gs_ui_icons)
