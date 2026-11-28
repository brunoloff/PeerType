# The interface: C++ items and the QML, as the static PeerType module (imported in main.cpp
# with Q_IMPORT_QML_PLUGIN).
set_source_files_properties(qml/Theme.qml qml/Icons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_library(peertype_ui STATIC)
qt_add_qml_module(peertype_ui URI PeerType VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/PeerType"
    SOURCES workspace.cpp workspace.hpp page_model.cpp page_model.hpp page_images.cpp
        page_images.hpp typst_editor.cpp typst_editor.hpp typst_highlighter.cpp
        typst_highlighter.hpp editor_gutter.cpp editor_gutter.hpp history_model.cpp
        history_model.hpp page_carets.cpp page_carets.hpp app_settings.cpp app_settings.hpp workspace_tools.cpp updater.cpp updater.hpp
        workspace_cards.cpp
    QML_FILES qml/AboutDialog.qml qml/CloneDialog.qml qml/CommandPalette.qml
        qml/CommitDetail.qml qml/CommitRow.qml qml/CompletionPopup.qml qml/EditContextMenu.qml
        qml/ConflictBanner.qml qml/ConflictCard.qml qml/DiffRow.qml qml/EditMenu.qml qml/FormatBar.qml qml/FormatShortcuts.qml
        qml/EditorPane.qml qml/FileMenu.qml qml/FilesPanel.qml qml/HelpMenu.qml
        qml/HistoryPanel.qml qml/Icons.qml qml/JoinDialog.qml qml/Main.qml
        qml/MenuButton.qml qml/NewFileDialog.qml qml/OutlinePanel.qml qml/PageCursors.qml qml/PageImage.qml qml/PageLens.qml qml/LinkLens.qml qml/PageMotion.qml qml/PagesWindow.qml qml/UpdateStatus.qml qml/PageMouse.qml
        qml/PreviewPane.qml qml/Problems.qml qml/PushPopover.qml qml/Rail.qml
        qml/RemoteCursors.qml qml/SearchPanel.qml qml/SessionMenu.qml
        qml/SettingsDialog.qml qml/SourceLens.qml qml/SourceText.qml qml/ShareDialog.qml qml/SidePanel.qml qml/StatusStrip.qml
        qml/Theme.qml qml/TopBar.qml qml/ViewMenu.qml qml/Welcome.qml
        qml/CardFrame.qml qml/PageCards.qml qml/ParamEditor.qml qml/CallInspector.qml qml/TableStrip.qml
        qml/RefCard.qml qml/CiteCard.qml qml/SupplementField.qml qml/PickerField.qml qml/LabelField.qml
        qml/FigureCard.qml qml/FootnoteCard.qml qml/GeneratedCard.qml qml/StylePanel.qml
        qml/SpacerMarkers.qml qml/SpacerMarker.qml qml/NoPages.qml qml/ZoomBar.qml qml/Cards.js qml/Tables.js
        qml/controls/Avatar.qml qml/controls/Badge.qml qml/controls/Card.qml qml/controls/FormatButton.qml
        qml/controls/Hairline.qml qml/controls/Icon.qml qml/controls/ListRow.qml
        qml/controls/PButton.qml qml/controls/PCheckBox.qml qml/controls/PComboBox.qml
        qml/controls/PDialog.qml qml/controls/PMenu.qml qml/controls/PMenuItem.qml
        qml/controls/PMenuSeparator.qml qml/controls/PTextField.qml qml/controls/PSlider.qml
        qml/controls/SectionTitle.qml qml/controls/Segmented.qml qml/controls/UiText.qml
    RESOURCES fonts/InterVariable.ttf fonts/JetBrainsMono-Variable.ttf
        fonts/tabler-icons-subset.ttf)
target_include_directories(peertype_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(peertype_ui PUBLIC peertype_project peertype_session peertype_update Qt6::Network Qt6::Quick Qt6::QuickControls2
    PRIVATE peertype_typst_engine)
target_compile_options(peertype_ui PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:${peertype_warning_flags}>)

# The release version, from VERSION, for the About box and the updater.
target_compile_definitions(peertype_ui PRIVATE PEERTYPE_VERSION="${PROJECT_VERSION}")
