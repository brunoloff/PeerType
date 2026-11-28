# PeerType — features

Everything PeerType does, as an inventory for testing. Each feature has an ID (for test names
and bug reports), how to trigger it, and what should happen. "Page side" means the cursor is
active on the rendered pages; "source side" means it is active in the source editor.

Status: written 2026-11-27, at version 0.1.0.

Which tests cover each feature, and the manual checks for the rest: [testing.md](testing.md).

## Contents

1. [Projects and files](#1-projects-and-files)
2. [Source editor](#2-source-editor)
3. [Syntax colouring and completion](#3-syntax-colouring-and-completion)
4. [Compiling and the preview](#4-compiling-and-the-preview)
5. [The shared cursor and the active side](#5-the-shared-cursor-and-the-active-side)
6. [Editing on the pages](#6-editing-on-the-pages)
7. [Math lens](#7-math-lens)
8. [Link card](#8-link-card)
9. [Formatting toolbar and shortcuts](#9-formatting-toolbar-and-shortcuts)
10. [Layouts, panels and zoom](#10-layouts-panels-and-zoom)
11. [Navigation: outline, search, palette, problems](#11-navigation-outline-search-palette-problems)
12. [Live sessions](#12-live-sessions)
13. [Other people's cursors](#13-other-peoples-cursors)
14. [Committing: the scribe, autosave, save and push](#14-committing-the-scribe-autosave-save-and-push)
15. [Changes from outside and conflicts](#15-changes-from-outside-and-conflicts)
16. [Authorship](#16-authorship)
17. [History](#17-history)
18. [Settings, environment and launch](#18-settings-environment-and-launch)
19. [Page-side editing widgets](#19-page-side-editing-widgets)
20. [Performance guarantees](#20-performance-guarantees)

---

## 1. Projects and files

| ID | Feature | How | Expected |
|---|---|---|---|
| PR-01 | Welcome screen | Start without a project | Open folder, Clone repository, Join with a code, and a Recent list |
| PR-02 | Open a folder | Ctrl+O, File → Open project…, Welcome → Open folder | The folder opens; its last commit is the session's starting text; uncommitted working-tree changes count as your edits |
| PR-03 | Open a folder inside a repository | Open a subfolder of a git checkout | Works on that folder only (paths relative to it); commits replace only that folder's files |
| PR-04 | Folder without git | Open a plain folder | Edits save to the folder only ("Saves to folder only"); no history, no push |
| PR-05 | Recent projects | Welcome screen | The last ten projects, newest first; clicking reopens |
| PR-06 | Open from the command line | `peertype path/to/project` | Opens that project directly |
| PR-07 | Clone a repository | File → Clone repository…, Welcome | Clones with git (your credentials) into the chosen folder and opens it |
| PR-08 | Files panel | Rail → Files | A tree: folders (collapsible, chevron) before files, each by name; text files open on click, others dimmed; the main file marked |
| PR-09 | New file | File → New file | Creates a text file at a path (subfolders allowed), opens it |
| PR-21 | New folder | Files panel's folder button, a folder's row button or its right-click menu | Made on disk inside the project (or that folder) and shown, though empty (git keeps no empty folders) |
| PR-22 | New file in a folder | A folder's row button (on hover) or right-click → New file here | The file is made inside that folder, which opens to show it |
| PR-10 | Delete a file | Files panel → file menu → Delete | Removes the file from the project (and the session) |
| PR-11 | Main file | Files panel → file menu → Compile this file | That file is compiled; the choice is remembered per project folder and restored on reopening |
| PR-23 | Compile the file at hand | Ctrl+Enter from a Typst file the compiled document does not use (not main, not included, imported or read) | That file becomes the compiled one, with a notice; the pages show it and the cursor on them |
| PR-12 | Default main file | Open a project for the first time | `main.typ` if present, else a sensible first file |
| PR-13 | Edits reach the disk | Type, wait for autosave | The files in the folder are rewritten with the session's text |
| PR-14 | Changes by other programs | Edit a project file in another editor while open | The change is merged into the session as your edit |
| PR-15 | Binary files | Images, fonts, PDFs in the folder | Available to Typst; not editable as text |
| PR-16 | Size limits | Very large or non-UTF-8 text files | Text over 4 MB or not UTF-8 is treated as binary |
| PR-17 | Hidden files | `.git` and dot-folders | Never read into the project |
| PR-18 | Import an image | Toolbar → figure, pick an image anywhere | Copied into `images/` and inserted as a figure |
| PR-19 | Export PDF | Ctrl+E, File → Export PDF… | Writes the compiled document as PDF |
| PR-20 | Quit | File → Quit | Saves; pushes first if set (see ST-08) |

## 2. Source editor

| ID | Feature | How | Expected |
|---|---|---|---|
| ED-01 | Typing and editing | Type in the source | Ordinary text editing; changes compile and show on the pages |
| ED-02 | Line numbers | Gutter | Shown; the current line highlighted |
| ED-03 | Wrap long lines | Settings → Editor → Long lines | Wraps to the editor's width, or not |
| ED-04 | Undo / redo | Ctrl+Z, Ctrl+Shift+Z, Edit menu | Qt's undo (note: also undoes peers' changes) |
| ED-05 | Cut, copy, paste, select all | Shortcuts, Edit menu, right-click menu | Work on the selection; paste inserts plain text |
| ED-06 | Right-click menu | Right-click in the source | Cut, Copy, Paste, Select all |
| ED-07 | Enter in a list | Enter at the end of a list item | New item with the same marker; Enter on an empty item ends the list |
| ED-08 | Shift+Enter | In markup | Inserts a line break (`\`) |
| ED-09 | Ctrl+Up / Ctrl+Down | Source side | Move by paragraphs (Shift selects) |
| ED-10 | PgUp / PgDown | Source side | Cursor and view move a screen; Shift selects |
| ED-11 | Wheel scrolling | Wheel over the source | 4 lines per notch; touchpads by their movement |
| ED-12 | Font size zoom | Ctrl+wheel over the source, Ctrl+plus/minus/0 with the source active | Font size 9–32, remembered; partial wheel steps add up |
| ED-13 | Double / triple click | In the source | Selects a word / a line |
| ED-14 | Esc | With a selection | Clears it |
| ED-15 | Long documents | A 300 KB file | Typing stays immediate (only the visible text is redrawn) |
| ED-16 | Blinking cursor | — | Blinks only while the source is the active side |
| ED-17 | My name by the cursor | Switching sides | Shown for 2 seconds by the cursor |

## 3. Syntax colouring and completion

| ID | Feature | How | Expected |
|---|---|---|---|
| SY-01 | Typst colouring | Open a `.typ` file | Headings, strong, emphasis, links, labels, references, raw, keywords, functions, strings, numbers, math, comments, escapes, errors coloured (Typst's own parser) |
| SY-02 | Colours follow edits | Type | Edited lines recoloured at once; the whole file re-read in the background shortly after |
| SY-03 | Colours after opening | Open a project or switch files | Text always coloured (regression: sometimes stayed plain) |
| SY-04 | Completion | Ctrl+Space, or typing `#` | A list of completions (functions, variables, labels…); arrows, Enter or Tab to apply, Esc to close |
| SY-05 | Completion placeholders | Apply a snippet completion | Cursor goes to the first placeholder |
| SY-06 | Label completion | `@` (toolbar reference button) | Lists the project's labels |

## 4. Compiling and the preview

| ID | Feature | How | Expected |
|---|---|---|---|
| CP-01 | Live compile | Type | The main file recompiles on every change, in the background |
| CP-02 | Status | Status strip | "Compiled in N ms", or the error count |
| CP-03 | Errors keep the pages | Introduce an error | The last good pages stay (no flash to empty) |
| CP-04 | No pages yet | Broken first compile | The preview explains, with the error |
| CP-05 | Only changed pages redrawn | Edit page 40 of 91 | Only that page re-rendered; no flicker |
| CP-06 | Visible pages first | Open a long document | Pages in view render before others |
| CP-07 | Preview zoom | Ctrl+wheel over the pages, the zoom bar (− 100% +), Ctrl+plus/minus/0 with the pages active | 25%–400%; sharp after re-render |
| CP-08 | Page wheel scrolling | Wheel over the pages | 120 px per notch; touchpads by their movement, sideways when wider than the view |
| CP-09 | Fast recompiles | Edit a large document | Each compile starts from the last one's positions (usually one layout pass) |
| CP-10 | Fonts | Settings → Packages and fonts | Typst's own fonts always; system fonts if allowed (next start) |
| CP-11 | Packages | `#import "@preview/…"` | Downloaded once into the cache if allowed |
| CP-12 | Bibliographies | `#bibliography("refs.bib")` | Compiles with the project's .bib |
| CP-13 | Include other files | `#include "notes.typ"` | Compiled, and their positions map to that file |

## 5. The shared cursor and the active side

| ID | Feature | How | Expected |
|---|---|---|---|
| CU-01 | One cursor, two sides | — | Source and pages share a cursor; one side is active (blinks, takes typing) |
| CU-02 | Cursor on the pages | Move the cursor in the source | Drawn at the right place on the pages, faded while the source is active |
| CU-03 | Code positions | Cursor in code that draws nothing | Faded caret at the nearest text |
| CU-04 | Trailing space | Type a space after a word | The page caret moves a space on |
| CU-05 | Switch sides | Ctrl+Enter, the button beside Share, Ctrl+click | Switches; name shown 2 s on both sides |
| CU-06 | Click on the pages | Click text on a page | Cursor goes there in the source; pages become active; neither view jumps (the source scrolls only if the cursor is out of view) |
| CU-07 | Ctrl+click on the pages | Ctrl+click | Cursor goes there, the source becomes active, name tag shown |
| CU-08 | Reveal the cursor | Ctrl+Enter / View → Show cursor on pages | Pages scroll to it (unless in view) and a ring pulses |
| CU-09 | Pages follow the cursor | Page side: arrows, typing, PgDown past the view's edge | Pages scroll just enough to keep it in view |
| CU-10 | Selections on the pages | Select in the source | Drawn on the pages like an editor's selection |
| CU-11 | Math carets | Cursor in a complex equation | Carets at sensible glyph edges, tall for big operators |
| CU-12 | Stale pages | Latest compile failed | My page caret hides where the pages are out of date |

## 6. Editing on the pages

| ID | Feature | How | Expected |
|---|---|---|---|
| PG-01 | Typing on the pages | Page side, type | Edits the source at the cursor |
| PG-02 | Left / Right | Page side | Step to where the cursor visibly moves, passing over code (a link's `#link(…)[`) to the next text; stop on entering an equation |
| PG-03 | Up / Down | Page side | A line of the pages up/down as they show it, keeping the column; an equation counts as one line; through tables across pages (repeated headers too); into and out of included files (opening that file), but a Shift selection stops at a file's edge |
| PG-04 | Home / End | Page side | Ends of the page line |
| PG-05 | Ctrl+Up / Ctrl+Down | Page side | By paragraphs |
| PG-06 | PgUp / PgDown | Page side | A screen of the pages; cursor to the text at the same place in view |
| PG-07 | Shift + any move | Page side | Extends the selection |
| PG-08 | Mouse selection | Drag, Shift+click | Selects on the pages, mirrored in the source |
| PG-09 | Double / triple click | On the pages | Word / line, dragging on by words or lines |
| PG-10 | Right-click menu | On the pages | Cut, Copy, Paste, Select all (cursor moves there first if outside the selection) |
| PG-11 | Copy and paste | Page side | Uses the source text |
| PG-12 | Enter | Page side | New paragraph, or new list item; the caret goes to the start of the new line though nothing is drawn there yet |
| PG-13 | Shift+Enter | Page side | Line break; the caret goes to the next line's start |
| PG-16 | Backspace over a whitespace run | Page side, in markup, after two or more spaces/newlines (shown as one space or one paragraph break) | The whole run goes in one keystroke |
| PG-14 | Esc | Page side | Clears the selection |
| PG-15 | Drag across files | Drag from one file's text into another's | Selects nothing |

## 7. Math lens

| ID | Feature | How | Expected |
|---|---|---|---|
| ML-01 | Opens in equations | Page side, cursor into `$…$` | A card under the equation shows its source, with the cursor |
| ML-02 | Display math gap | Display equation | The page opens a gap for the lens |
| ML-03 | Inline math | Inline equation | Lens floats over the lines below |
| ML-04 | Typing in the lens | Type | Edits the equation in one step (no half-compiled states) |
| ML-05 | Leaving | Arrows past its ends, Up/Down past first/last line, Esc, Ctrl+Enter | To the equation's edge, the page line above/below, after the equation, or the source |
| ML-06 | Shift in the lens | Shift+arrows | Selection carried out of the lens |
| ML-07 | Errors | Error inside the equation | Shown in the lens footer; the equation faded on the page |
| ML-08 | Remote edits | Someone edits the equation | Lens shows the new text |

## 8. Link card

| ID | Feature | How | Expected |
|---|---|---|---|
| LK-01 | Opens on links | Page side, cursor inside `#link(…)[…]`, `#link(<label>)[…]` or a bare URL | A card under the line: the destination, Open, Remove link |
| LK-02 | Edit the destination | Click the field, type, Enter | The source's destination changes (quoted for addresses, as-is for labels); Esc restores |
| LK-03 | Open | Open button (addresses only) | Opens in the browser |
| LK-06 | Go to | Go to button (label links, `#link(<x>)[…]`) | Source and pages go to what the label marks, the cursor at its first text |
| LK-04 | Remove link | Button (links with text) | Keeps the text, drops the link |
| LK-05 | Typing stays on the page | Card open, type | Edits the link's visible text |
| LK-07 | New link on the pages | Select text on the pages, Ctrl+Shift+K | The card opens with its address field selected; type the address, Enter |

## 9. Formatting toolbar and shortcuts

| ID | Feature | How | Expected |
|---|---|---|---|
| FM-01 | Paragraph style | Toolbar dropdown, Ctrl+Alt+0–3 | Body text, Heading 1–3, bullet/numbered list, quote |
| FM-02 | Inline styles | Buttons; Ctrl+B, Ctrl+I, Ctrl+U, Ctrl+Shift+X, Ctrl+Shift+C | Bold, italic, underline, strikethrough, code; markup where it works, function form inside words/across paragraphs |
| FM-03 | More styles | Buttons | Highlight, superscript, subscript |
| FM-04 | Toggle off | Button with the style on | Removes the style around the cursor/selection |
| FM-05 | Word at the cursor | No selection | Styles the word under the cursor |
| FM-06 | Lit buttons | Move the cursor | Buttons show the styles in effect |
| FM-07 | Faded buttons | Cursor in code or math | Buttons that don't apply fade |
| FM-08 | Lists | Ctrl+Shift+8 / Ctrl+Shift+7 | Bullet / numbered list on the selected lines (toggle) |
| FM-09 | Math | Ctrl+M, Ctrl+Shift+M | Inline / display math (toggle) |
| FM-10 | Link | Ctrl+Shift+K | Wraps in `#link("https://")[…]` with the address selected; a selected address links itself |
| FM-11 | Footnote | Ctrl+Alt+F | Wraps in `#footnote[…]` |
| FM-12 | Reference | @ button | Inserts `@` and offers labels |
| FM-13 | Figure | Image button | Pick an image; copied into the project, figure inserted |
| FM-14 | Table | Table button | Inserts a 2×2 table |
| FM-15 | Both windows | Separate-windows layout | Both windows' toolbars and shortcuts work |

## 10. Layouts, panels and zoom

| ID | Feature | How | Expected |
|---|---|---|---|
| LY-01 | Side by side | View → layout | Source and pages split, resizable divider |
| LY-02 | One side at a time | View → layout | Only the active side shows; switch with Ctrl+Enter or the button beside Share |
| LY-03 | Separate windows | View → Pages in a separate window | Pages in their own window with their own toolbar; typing there edits the source; Ctrl+Enter brings the other window forward |
| LY-04 | Closing the pages window | Close it | Back to side by side |
| LY-05 | Layout remembered | Restart | Same layout |
| LY-14 | Next layout | Ctrl+\, palette | Side by side → one side at a time → separate windows → side by side; the View menu shows Ctrl+\ by the next one |
| LY-06 | Side panels | Rail: Files, Outline, Search, History; Settings at the bottom | Switch panels |
| LY-07 | Hide the side panel | Click the open panel's tab; View → Hide side panel | Panel hidden, editor wider; any tab brings it back |
| LY-08 | Zoom the active side | Ctrl+plus/minus/0, View menu | Font size or page zoom, whichever side is active |
| LY-09 | Window icon | Desktop | PeerType's icon at every size |
| LY-10 | Menus | File, Edit, View, Session, Help | Every item works; shortcuts shown |
| LY-11 | Keyboard shortcuts help | Help → Keyboard shortcuts | Lists them |
| LY-12 | About | Help → About PeerType | Version and licenses |
| LY-13 | Typst documentation | Help menu | Opens the docs in the browser |

## 11. Navigation: outline, search, palette, problems

| ID | Feature | How | Expected |
|---|---|---|---|
| NV-01 | Outline | Rail → Outline | Headings (`= …` and `#heading(…)[…]`, with levels), figures, labels where they are defined (not where passed to a function, as in `#link(<x>)`); main file first |
| NV-02 | Outline jump | Click an entry | Source and pages go there |
| NV-03 | Who is where | Live session | The outline shows who is in which section |
| NV-04 | Errors by section | Errors | The outline marks the sections with errors |
| NV-05 | Search | Ctrl+F, Ctrl+Shift+F, Edit → Find | Searches all files, the current file's matches first; a one-line selection becomes the query; Enter goes to the first, Esc back |
| NV-06 | Search jump | Click a result | Source and pages go there |
| NV-07 | Command palette | Ctrl+K, Edit → Go to… | Headings, labels, files and commands as you type (text visible); arrows, Enter |
| NV-08 | Problems | Click the error count | Errors and warnings with hints; click to jump |
| NV-09 | Line and column | Status strip | "Ln N, Col M" |

## 12. Live sessions

| ID | Feature | How | Expected |
|---|---|---|---|
| LS-01 | Start a session | Share → Start a session | An invite code (`peertype:…`) to copy |
| LS-02 | New code | Share → New code | The old code stops working (others must rejoin) |
| LS-03 | Join | Session → Join with a code…, Welcome | Paste the code, pick your clone (or where to clone); joins |
| LS-04 | Join on start | `PEERTYPE_JOIN=code` | Joins as soon as the project opens |
| LS-05 | Live editing | Two people type | Both see each other's edits at once |
| LS-06 | People in the session | Share dialog | Names, colours, who is the scribe |
| LS-07 | Leave | Session → Leave the session | Leaves; pushes what you wrote first if needed |
| LS-08 | Different commit | A peer on another commit | Listed but not synced |
| LS-09 | Offline | `PEERTYPE_NETWORK=off` | Works alone; no network |
| LS-10 | Network settings | Settings → Network | Discovery servers, DHT bootstrap, STUN, TURN |
| LS-11 | Large projects | Big files | Catch-up in parts; no size limit |

## 13. Other people's cursors

| ID | Feature | How | Expected |
|---|---|---|---|
| RC-01 | In the editor | A peer moves | Their cursor and selection in their colour |
| RC-02 | On the pages | A peer moves | Their caret and selection drawn on the pages |
| RC-03 | Names | Settings → Collaboration → names | Names by their cursors, or not |
| RC-04 | Cursors on pages toggle | Settings → Show cursors on the pages | On or off for everyone's carets |
| RC-05 | Lossy channel | — | Cursor updates use the unreliable (UDP-like) channel |

## 14. Committing: the scribe, autosave, save and push

| ID | Feature | How | Expected |
|---|---|---|---|
| CM-01 | Scribe | Session with several devices | One device that can push commits for everyone (lowest device key) |
| CM-02 | Autosave | Edit | About every 30 s (Settings) to `peertype/live/<branch>`, pushed |
| CM-03 | Push after quiet | Stop typing for a minute (Settings) | One commit per author on the real branch |
| CM-04 | Save and push | Ctrl+S, File/Session menu, the badge | Pushes now; others' Ctrl+S asks the scribe |
| CM-05 | Per-author commits | Several people edited | One commit each, authored by that person, committed by the scribe, with `Pushed-with: PeerType` |
| CM-06 | Push badge | Top bar | "Not pushed" / pushed state; click to preview |
| CM-07 | Push preview | Click the badge | The commits a push would make, with editable messages; Push or Save to folder only |
| CM-08 | Remote moved | Someone pushed meanwhile | Fetch, merge, push; never forced |
| CM-09 | No push access | Can't push | Editing still works; someone who can commits for you |
| CM-10 | Push on quit | Settings → When quitting | Up to 15 s to push first |
| CM-11 | Pending edits | Crash or offline | Kept in the folder; counted as yours on reopening |

## 15. Changes from outside and conflicts

| ID | Feature | How | Expected |
|---|---|---|---|
| CF-01 | Remote merge | A commit pushed from elsewhere | Merged into everyone's live text |
| CF-02 | Conflict cards | Overlapping changes | Cards in the editor: Keep this / Keep both / Edit by hand |
| CF-03 | Conflict banner | Conflicts present | Banner with Next |
| CF-04 | Push waits | Unresolved conflicts | Pushing waits until resolved |

## 16. Authorship

| ID | Feature | How | Expected |
|---|---|---|---|
| AU-01 | Author margin | Settings → In the margin, View menu | Lines coloured by who last wrote them (git blame + session) |
| AU-02 | Person colours | — | Each person has a stable colour, used everywhere |
| AU-03 | Identity | Settings → Account | Name and email (default: git's) |

## 17. History

| ID | Feature | How | Expected |
|---|---|---|---|
| HI-01 | History panel | Rail → History, Ctrl+Shift+H | Pushes grouped, with per-author commits; unpushed edits at the top |
| HI-02 | Filters | All / This file / Mine | Filters the list |
| HI-03 | File history | Files panel or Session menu → History of this file | Only that file's commits |
| HI-04 | Commit detail | Click a commit | Changed text files line by line; added/removed/binary files by size ("Added · 323.2 KB") |
| HI-05 | Big commits are fast | A commit adding many large files | Shows quickly; file contents are not read |
| HI-06 | Preview at a commit | Select a commit | The pages show the document as it was ("Showing …", Back to now) |
| HI-07 | Compare with now | Button | Diff from that commit to the current text |
| HI-08 | Restore | Button (with confirmation) | The session's text becomes the commit's, as your edit |

## 18. Settings, environment and launch

| ID | Feature | How | Expected |
|---|---|---|---|
| ST-01 | Settings dialog | Ctrl+, | Account, Editor, Collaboration, Network, Packages and fonts |
| ST-02 | Persistence | Change, restart | Kept in the data folder's `settings.json`; bad values clamped |
| ST-03 | Environment | `PEERTYPE_*` variables (see README) | Take precedence over settings |
| ST-04 | Data folder | `PEERTYPE_DATA_DIR` | Keys, settings, secrets, package cache there; migrated from the old "PeerTex" folder once |
| ST-05 | Dev launcher | "PeerType (Dev)" desktop entry | Starts the local dev build |
| ST-06 | Screenshot mode | `PEERTYPE_SCREENSHOT=file.png` | Saves the window after a delay and quits (for testing) |
| ST-07 | Start screen | `PEERTYPE_SCREEN` | Opens on a given screen (testing) |
| ST-08 | Push on quit | Settings | See CM-10 |
| ST-09 | Version | Welcome screen (bottom), Help → About PeerType | "PeerType 0.1.1" |
| ST-10 | Updates | Started as an AppImage, with the network on | Checks GitHub's latest release; a newer one shows "Version X is available" with Update: downloads it beside the running one, checks its SHA-256, makes launchers run it, removes the old one, then Restart now. Other builds show Download (the release's page). A damaged download changes nothing |

## 19. Page-side editing widgets

Cards that open on the page side when the cursor is in a construct whose source is not visible
or not editable by typing on the page, in all three layouts. (The figure card's Replace file
dialog has not been tried in the app yet.)

| ID | Widget | Expected |
|---|---|---|
| WG-01 | Call inspector | Typed controls for the parameters of the call at the cursor (lengths with units, colours, alignments, switches, text); opens under the whole call (a block's bottom edge) |
| WG-02 | Spacer markers | `#v`, `#h`, `#pagebreak()`, `#colbreak()` get a margin marker the cursor can land on |
| WG-03 | Table strip | In a table cell: insert/delete rows and columns, merge cells, column widths, header row |
| WG-04 | Reference card | `@label` / `#ref`: label picker, supplement, Go to |
| WG-05 | Citation card | `@key` / `#cite`: search the .bib by title/author, supplement, form |
| WG-06 | Label chip | Add or rename a label on headings, figures, equations; renaming updates every reference |
| WG-07 | Figure card | Replace image, width, placement, kind, label |
| WG-08 | Footnote card | The footnote's text, editable at its marker |
| WG-09 | Document style panel | Set rules with the same parameter editors |
| WG-10 | Generated card | On text made by code: where it comes from, Ctrl+Enter to the source |

## 20. Performance guarantees

Measured on a 330 KB, 91-page document; regressions here are bugs.

| ID | Guarantee | Expected |
|---|---|---|
| PF-01 | Keystroke to page | About 90 ms (compile ~50 ms, page render ~8 ms) |
| PF-02 | Typing never stalls | No per-keystroke work over the whole document on the interface thread |
| PF-03 | Caret placement | A few ms (searches only the pages showing the text) |
| PF-04 | Selection on the pages | ~30 ms for a selection across pages |
| PF-05 | Background work | Colours, toolbar styles, history and past-commit files are read off the interface thread |
| PF-06 | Fast typing | Edits during a compile join the next one; no queue builds up |
