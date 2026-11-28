# PeerType — testing

How each feature in [features.md](features.md) is tested, and the manual checks for those that
cannot be automated. Status: 2026-11-27.

## Running the tests

```bash
cmake --build build/linux && ctest --preset linux          # C++, QML and app tests
cd engine && RUSTUP_TOOLCHAIN=1.96.1 cargo test --release   # the Typst engine
```

Layers:

| Layer | Where | Runs |
|---|---|---|
| Engine | `engine/tests/*.rs` (shared fixtures in `engine/tests/common/`) | `cargo test` |
| C++ | `tests/*_test.cpp` (GoogleTest) | `ctest` |
| QML components | `tests/qml/tst_*.qml` (`qmltestrunner`) | `ctest` (`qml_tests`) |
| The whole app | `tests/app/tst_*.qml` (Qt Quick Test, `peertype_app_tests`) | `ctest` (`app_tests`) |
| The app binary | `tests/screenshot_test.cmake` | `ctest` (`app_screenshot`) |

### The app tests (`tests/app`)

`peertype_app_tests` runs PeerType's real main window (`Main.qml`) with the app's own
`Workspace`, in a temporary data folder with the network off, and drives it with keys and
clicks. `AppCase.qml` is the base of every test file: it opens a project made for the test
(`AppTest.makeProject`, optionally a git repository with a bare remote), waits for compiles and
carets (`settle`, `caretSettled`), and has helpers for both sides (`toPage`, `toSource`,
`press`, `type`, `place`, `clickPage`, `myCaret`, `caretOf`). The parts it drives are reached
through read-only aliases marked "for the app's tests" in `Main.qml`, `PreviewPane.qml`,
`EditorPane.qml`, `SidePanel.qml` and `PageCards.qml`.

One file, or some of its functions:

```bash
QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME= build/linux/tests/peertype_app_tests \
    -input tests/app/tst_page_motion.qml PageMotion::test_down_keeps_the_column
```

`tst_real_document.qml` walks the page-side keys (Right, Left, Down, Up from about 50 places)
through a real document. It is skipped unless it is given one, and works on a copy:

```bash
PEERTYPE_TEST_FOLDER=~/some/project PEERTYPE_TEST_FILE=main.typ QT_QPA_PLATFORM=offscreen \
    build/linux/tests/peertype_app_tests -input tests/app/tst_real_document.qml
```

Keys and clicks in a row are given the event loop between them, as a person's are
(`clicksAt` in `tst_page_mouse.qml`). A map read out of a list property (`Workspace.carets.carets`)
stays a live view of that property in Qt 6: tests copy carets before comparing old with new.

## Coverage by feature

Files are in `tests/app/` unless another folder is named. Engine files are in `engine/tests/`.

### 1. Projects and files

| ID | Tests |
|---|---|
| PR-01 | Manual: start without a project; the Welcome screen shows Open folder, Clone, Join, Recent |
| PR-02 | `tst_project` (opens with its files), `project_test` ProjectStartsFromTheCommit… |
| PR-03 | `tst_app_misc` test_subfolder_of_a_repository, `git_test` ReplacesOnlyTheSubtree |
| PR-04 | `tst_app_misc` test_plain_folder, `project_test` OpensFoldersOutsideRepositories |
| PR-05 | `tst_app_misc` test_recents, `authorship_test` Settings.RecentsKeepTheNewestTen |
| PR-06 | `app_screenshot` (the project named on the command line opens) |
| PR-07 | `tst_project` test_clone_opens_the_clone |
| PR-08 | `tst_project` test_files_panel_opens_text_files, `file_tree_test` FileTree.* (tree order, collapsing) |
| PR-09, PR-10, PR-11 | `tst_project` test_new_file_main_file_and_delete, `authorship_test` Settings.MainFilesAreRememberedPerProject |
| PR-12 | `tst_project` test_opens_with_its_files |
| PR-13 | `tst_project` test_edits_reach_the_disk, `project_test` ProjectEditsCompileAndSave |
| PR-14 | `tst_project` test_changes_by_other_programs, `project_test` EditsFromOtherPrograms… |
| PR-15, PR-16 | `project_test` FolderFiles.ClassifiesTextsAndBinaries, TakesImagesWhileOpen |
| PR-17 | `tst_project` test_opens_with_its_files, `project_test` HiddenCommittedFilesAreLeftAlone, FolderFiles.HiddenPaths… |
| PR-18 | `tst_formatting` test_import_image |
| PR-19 | `tst_project` test_export_pdf |
| PR-20 | Manual: File → Quit saves (and pushes if set, see CM-10) and the app exits |
| PR-23 | `tst_project` test_ctrl_enter_compiles_an_unused_file, engine `a_compile_lists_the_files_it_used` |
| ST-09, ST-10 | `release_test` Release.* (versions, release parsing, checksums, names, launchers), `updater_test` UpdaterTest.* (install end to end from file URLs, damaged download, same version, non-AppImage); manual: Restart now starts the new AppImage |
| PR-21, PR-22 | `file_tree_test` FileTree.EmptyFoldersShowWithTheirParents, `tst_project` test_new_folder_and_a_file_in_it, test_file_tree_folds_folders; manual: a folder's row buttons (hover) and right-click menu |

### 2. Source editor

| ID | Tests |
|---|---|
| ED-01 | `tst_source_editor` test_typing_compiles |
| ED-02 | `tst_source_editor` test_line_and_column; manual: the gutter highlights the current line |
| ED-03 | `tst_source_editor` test_wrap_long_lines |
| ED-04, ED-05 | `tst_source_editor` test_undo_redo_cut_copy_paste, `tst_page_editing` test_undo_and_redo |
| ED-06 | `tst_source_editor` test_right_click_menu |
| ED-07 | `tst_source_editor` test_enter_in_a_list_continues_it, test_enter_on_an_empty_item_ends_the_list |
| ED-08 | `tst_source_editor` test_shift_enter_inserts_a_line_break |
| ED-09 | `tst_source_editor` test_ctrl_down_and_up_by_paragraphs |
| ED-10 | `tst_source_editor` test_page_down_and_up |
| ED-11 | `tst_source_editor` test_wheel_scrolls_four_lines_a_notch |
| ED-12 | `tst_source_editor` test_ctrl_wheel_font_size, `tst_page_mouse` test_zoom_shortcuts_act_on_the_active_side |
| ED-13, ED-14 | `tst_source_editor` test_double_and_triple_click, test_unit_bounds |
| ED-15 | `tst_source_editor` test_long_text_typing, `tst_performance` |
| ED-16 | `tst_source_editor` test_cursor_blinks_only_on_the_source_side; manual: watch the blink |
| ED-17 | `tst_page_mouse` test_ctrl_enter_switches_sides (name shown, then hidden after 2 s) |

### 3. Syntax colouring and completion

| ID | Tests |
|---|---|
| SY-01, SY-02 | `highlight_positions.rs`, `typst_highlighter_test` |
| SY-03 | `typst_highlighter_test` ReplacingAllTheTextColoursTheNewText |
| SY-04, SY-05 | `tst_formatting` test_completion_on_hash, test_completion_matching |
| SY-06 | `tst_formatting` test_reference_offers_labels |

### 4. Compiling and the preview

| ID | Tests |
|---|---|
| CP-01, CP-02 | `tst_source_editor` test_typing_compiles, `typst_world_test` Compiler.* |
| CP-03 | `tst_source_editor` test_error_count_shows, `tst_project` test_errors_keep_the_pages |
| CP-04 | `tst_app_misc` test_no_pages_yet; manual: the explanation reads well (`NoPages.qml`) |
| CP-05 | `tst_app_misc` test_only_changed_pages_redrawn |
| CP-06 | `page_images_test` PageSource.KnowsWhichPagesAreOnScreen |
| CP-07 | `tst_page_mouse` test_ctrl_wheel_zooms, test_zoom_limits, test_pages_get_wider_with_zoom, `tst_layouts` test_zoom_in_every_layout |
| CP-08 | `tst_page_mouse` test_wheel_scrolls_the_pages |
| CP-09 | `relayout_positions.rs`, `relayout.rs` |
| CP-10 | Manual: Settings → Packages and fonts → system fonts; after a restart a system font is usable |
| CP-11 | Manual (needs the network): `#import "@preview/…"` downloads once into the data folder's `packages` |
| CP-12 | `tst_project` test_bibliography_and_include_compile |
| CP-13 | `tst_project`, `tst_page_motion_hard`, `caret_positions.rs`, `relayout_positions.rs` |

### 5. The shared cursor and the active side

| ID | Tests |
|---|---|
| CU-01, CU-05 | `tst_page_mouse` test_ctrl_enter_switches_sides, `tst_layouts` |
| CU-02 | `tst_page_motion` test_caret_follows_source_cursor, `caret_positions.rs` |
| CU-03 | `tst_page_motion` test_caret_in_code, `caret_breaks.rs` |
| CU-04 | `tst_page_editing` test_trailing_space_moves_the_caret, `caret_breaks.rs` |
| CU-06 | `tst_page_mouse` test_click_puts_the_cursor_there, test_click_far_down…, `hit_positions.rs` |
| CU-07 | `tst_page_mouse` test_ctrl_click_makes_the_source_active |
| CU-08 | `tst_page_mouse` test_reveal_scrolls_to_the_cursor; manual: the ring pulses |
| CU-09 | `tst_page_motion_hard` test_pages_follow_the_cursor, test_page_down_and_up |
| CU-10 | `tst_page_motion` test_shift_selects_and_escape_clears, `selection_positions.rs` |
| CU-11 | `tst_math_lens` test_carets_inside_math, `math_positions.rs` |
| CU-12 | `tst_math_lens` test_errors_show_in_the_footer |

### 6. Editing on the pages

| ID | Tests |
|---|---|
| PG-01 | `tst_page_editing` test_typing_edits_the_source, `tst_layouts` test_page_side_works_in_every_layout |
| PG-02 | `tst_page_motion` (right/left through everything, link code), `tst_page_motion_hard` (tables), `tst_real_document` |
| PG-03 | `tst_page_motion` test_down_and_up_visit_every_line, `tst_page_motion_hard` (table across pages, included file), `table_pages.rs`, `tst_real_document` |
| PG-04 | `tst_page_motion` test_home_and_end, `tst_page_motion_hard` test_home_end_in_a_table_cell |
| PG-05 | `tst_page_motion` test_ctrl_down_by_paragraphs |
| PG-06 | `tst_page_motion_hard` test_page_down_and_up, test_shift_page_down_selects |
| PG-07 | `tst_page_motion` test_shift_selects…, test_shift_home_end, `tst_page_motion_hard` test_shift_down_stops_at_the_included_file |
| PG-08 | `tst_page_mouse` test_drag_selects, test_drag_backwards_selects, test_shift_click_extends |
| PG-09 | `tst_page_mouse` test_double_click_selects_a_word, test_triple_click_selects_a_line, test_double_click_and_drag_by_words |
| PG-10 | `tst_page_mouse` test_right_click_outside/inside_the_selection… |
| PG-11 | `tst_page_editing` test_copy_and_paste_use_the_source, test_cut_and_select_all |
| PG-12 | `tst_page_editing` test_enter_*, `caret_breaks.rs` |
| PG-13 | `tst_page_editing` test_shift_enter_breaks_the_line |
| PG-14 | `tst_page_motion` test_shift_selects_and_escape_clears |
| PG-15 | `tst_page_mouse` test_drag_across_files_selects_nothing |
| PG-16 | `tst_page_editing` test_backspace_* |

### 7. Math lens, 8. Link card

| ID | Tests |
|---|---|
| ML-01…ML-08 | `tst_math_lens` (one or more tests each, named by ID in comments), `math_positions.rs` |
| LK-01, LK-02 | `tst_link_card` test_opens_on_links, test_field_shows_destination, test_edit_destination_then_come_back, test_field_follows_source_edits, test_edit_label_destination, test_escape_restores; `inspect_test` FindsTheLinkAround…; `link_positions.rs` |
| LK-03 | Manual: the Open button opens the address in the browser |
| LK-04 | `tst_link_card` test_remove_link |
| LK-05 | `tst_link_card` test_typing_edits_body |
| LK-06 | `tst_link_card` test_go_to_label, `link_positions.rs` (label_place) |
| LK-07 | `tst_link_card` test_new_link_from_selection |

### 9. Formatting

| ID | Tests |
|---|---|
| FM-01 | `tst_formatting` test_paragraph_styles, test_quote_style |
| FM-02…FM-05 | `tst_formatting` test_inline_shortcuts, test_more_styles_and_toggle_off, test_word_at_the_cursor, test_inside_a_word…; `format_positions.rs` |
| FM-06, FM-07 | `tst_formatting` test_lit_and_faded_buttons, test_format_in_code_does_not_apply |
| FM-08 | `tst_formatting` test_lists_toggle |
| FM-09 | `tst_formatting` test_inline_shortcuts (math), test_display_math |
| FM-10 | `tst_formatting` test_link, test_link_on_an_address |
| FM-11 | `tst_formatting` test_inline_shortcuts (footnote) |
| FM-12 | `tst_formatting` test_reference_offers_labels |
| FM-13 | `tst_formatting` test_figure; manual: the image file dialog |
| FM-14 | `tst_formatting` test_table |
| FM-15 | `tst_layouts` test_format_shortcut_in_every_layout |

### 10. Layouts, panels and zoom

| ID | Tests |
|---|---|
| LY-01…LY-05, LY-14 | `tst_layouts` |
| LY-06, LY-07 | `tst_layouts` test_side_panels |
| LY-08 | `tst_layouts` test_zoom_in_every_layout, `tst_page_mouse` test_zoom_shortcuts… |
| LY-09 | Manual: the window and the task bar show PeerType's icon at small and large sizes |
| LY-10 | `tst_app_misc` test_edit_menu_actions, test_dialogs_open; manual: each menu opens and shows its shortcuts |
| LY-11, LY-12 | `tst_app_misc` test_dialogs_open; manual: read them |
| LY-13 | Manual: Help → Typst documentation opens typst.app/docs in the browser |

### 11. Navigation

| ID | Tests |
|---|---|
| NV-01, NV-02 | `tst_navigation` test_outline_*, `text_test` Outline.* |
| NV-03 | Manual (two devices): the outline shows a dot in each person's colour by their section |
| NV-04, NV-08 | `tst_navigation` test_problems |
| NV-05, NV-06 | `tst_navigation` test_search, test_ctrl_f_takes_the_selection, test_search_escape_goes_back |
| NV-07 | `tst_navigation` test_palette, test_palette_files_and_commands |
| NV-09 | `tst_source_editor` test_line_and_column |

### 12–15. Sessions, cursors, committing, conflicts

These need several devices and a network; the C++ session tests run two devices in one process
over a local DHT node.

| ID | Tests |
|---|---|
| LS-01, LS-02, LS-09 | `tst_app_misc` test_session_offline, `session_test` Invites.* |
| LS-03, LS-05, LS-06 | `session_test` TwoDevicesEditTogether |
| LS-04 | Manual: `PEERTYPE_JOIN=<code> peertype <folder>` joins once the project opens |
| LS-07 | `tst_app_misc` test_session_offline (leave); `session_test` TwoDevicesEditTogether (the other leaves) |
| LS-08 | Manual (two devices on different commits): listed in Share, "On commit …", not synced |
| LS-10 | Manual: Settings → Network fields are used on the next session (`mesh_config.cpp`) |
| LS-11 | `session_test` Parts.* |
| RC-01, RC-02, RC-05 | `session_test` TwoDevicesEditTogether (cursors reach the peer); manual: the colours on both sides |
| RC-03 | Manual: Settings → Collaboration → names on/off |
| RC-04 | `tst_app_misc` test_cursors_on_pages_toggle |
| CM-01, CM-05 | `session_test` TheScribeCommitsPerAuthorAndMergesWithTheRemote, `attribution_test` |
| CM-02, CM-03 | `session_test` (short intervals); manual: with the default 30 s / 60 s |
| CM-04, CM-06 | `tst_project` test_save_and_push_and_history |
| CM-07 | `tst_project` test_push_preview |
| CM-08 | `publish_test` PublishReportsDivergenceAndMergesTexts, FastForward…, `git_test` PushIsRejected… |
| CM-09 | Manual: a clone without push access keeps editing; a peer who can commits |
| CM-10, ST-08 | Manual: Settings → When quitting → push; quit with unpushed edits, the push happens within 15 s |
| CM-11 | `project_test` ProjectStartsFromTheCommitAndCountsTheWorkingTreeAsLocal |
| CF-01 | `project_test` RemoteChangesReachTheProjectsEditors, `publish_test` PublishReportsDivergence… |
| CF-02, CF-03 | `tst_app_misc` test_conflict_cards, `text_test` Conflicts.FindsBlocksAndResolves |
| CF-04 | Manual: with a conflict card open, Save and push waits until it is resolved |

### 16–18. Authorship, history, settings

| ID | Tests |
|---|---|
| AU-01, AU-02 | `tst_app_misc` test_author_margin, `authorship_test` |
| AU-03 | `tst_project` test_identity |
| HI-01…HI-04 | `tst_project` test_save_and_push_and_history, test_history_filters, `authorship_test` History.* |
| HI-05 | `commit_diff_test` AFirstCommitListsItsFilesBySize |
| HI-06 | `tst_project` test_preview_a_commit |
| HI-07, HI-08 | `tst_project` test_compare_and_restore, `project_test` ReplacedTextsReachTheEditors… |
| ST-01 | `tst_app_misc` test_dialogs_open; manual: each page of the dialog |
| ST-02 | `authorship_test` Settings.RoundTripAndClamp, `tst_layouts` test_layout_is_remembered |
| ST-03 | `tst_project` test_identity (PEERTYPE_NAME, PEERTYPE_EMAIL); every app test runs with PEERTYPE_NETWORK=off |
| ST-04 | `page_carets_test` DataFolder.IsAdoptedFromTheOldNameOnce; the app tests use PEERTYPE_DATA_DIR |
| ST-05 | Manual: the "PeerType (Dev)" desktop entry starts the local build |
| ST-06, ST-07 | `app_screenshot` |

### 19. Page-side widgets, 20. Performance

| ID | Tests |
|---|---|
| WG-01…WG-10 | `tst_page_cards` (which card opens where, placement, an edit through each card), `tests/qml/tst_cards.qml`, `tst_tables.qml`, `inspect_positions.rs`, `inspect_test`, `labels_test` |
| WG-07 | Also manual: the figure card's Replace… file dialog |
| PF-01…PF-04, PF-06 | `tst_performance` (bounds several times the measured times) |
| PF-05 | By design (`docs/design.md`): colours, styles, history and past commits are read on other threads; `tst_performance` fails if typing in a 330 KB file stalls |
