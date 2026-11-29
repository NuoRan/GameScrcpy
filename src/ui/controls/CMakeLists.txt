# GameScrcpy.Controls: the components of the v4 design system, drawn on Qt Quick Templates from the
# theme's tokens alone; tools/check_source_rules.py rejects bare colors, durations and sizes here.

find_package(Qt6 6.12 REQUIRED COMPONENTS ShaderTools)

set_source_files_properties(ModalStack.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(ToastStack.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_library(gs_ui_controls STATIC)
qt_add_qml_module(gs_ui_controls
    URI GameScrcpy.Controls
    VERSION 1.0
    IMPORT_PATH "${QT_QML_OUTPUT_DIRECTORY}"
    DEPENDENCIES QtQuick
    SOURCES
        BackdropClock.cpp
        BackdropClock.h
        ChildOrder.cpp
        ChildOrder.h
        FrostSource.cpp
        FrostSource.h
        MappedRect.cpp
        MappedRect.h
        PopupFollower.cpp
        PopupFollower.h
        SelectModel.cpp
        SelectModel.h
    QML_FILES
        AmbientBackdrop.qml
        Ambience.js
        Badge.qml
        Button.qml
        CameraZone.qml
        Card.qml
        Checkbox.qml
        ChoiceCard.qml
        Chip.qml
        CodeField.qml
        ConnectionStepper.qml
        ControlHint.qml
        ContentPanel.qml
        Dialog.qml
        EdgeGlow.qml
        FieldFrame.qml
        FilterChip.qml
        FloatingToolbar.qml
        FocusRing.qml
        Frosted.qml
        GlassPanel.qml
        Glint.qml
        HintDisc.qml
        HintLabel.qml
        HintMouse.qml
        HintPaths.js
        InfoButton.qml
        InlineAlert.qml
        JoystickRing.qml
        Keycap.qml
        KeyCaptureField.qml
        KeyHint.qml
        ListRow.qml
        Logo.qml
        MappingPreview.qml
        Menu.qml
        MenuItem.qml
        MenuLabel.qml
        MenuSeparator.qml
        ModalStack.qml
        NavItem.qml
        NavRail.qml
        NumberField.qml
        NumberScale.qml
        PageHeader.qml
        PageHost.qml
        PopupSurface.qml
        ProgressBar.qml
        RadioButton.qml
        RecordingCapsule.qml
        ScrollBar.qml
        SearchField.qml
        SectionLabel.qml
        SegmentedControl.qml
        Select.qml
        SelectRing.qml
        SettingsGroup.qml
        SettingsRow.qml
        SettingsSheet.qml
        Shadows.qml
        Skeleton.qml
        Slider.qml
        SoftShadow.qml
        Sparkline.qml
        Spinner.qml
        Stat.qml
        StateLayer.qml
        StatusCapsule.qml
        StatusPill.qml
        Switch.qml
        Tabs.qml
        TextField.qml
        TextFieldBase.qml
        Tile.qml
        Toast.qml
        ToastStack.qml
        ToolbarButton.qml
        ToolbarRevealArea.qml
        ToolbarSeparator.qml
        Tooltip.qml
        Workbench.qml
)

gs_quiet_qmlcachegen_warnings(gs_ui_controls)
qt_add_shaders(gs_ui_controls "gs_ui_controls_shaders"
    PREFIX "/qt/qml/GameScrcpy/Controls"
    FILES
        shaders/backdrop.frag
        shaders/glint.frag
        shaders/softshadow.frag
)
target_link_libraries(gs_ui_controls PRIVATE Qt6::QuickTemplates2 dwmapi gdi32 user32)
gs_apply_compiler_policy(gs_ui_controls)
