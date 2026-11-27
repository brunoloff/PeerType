# PeerType — design and plan

A peer-to-peer collaborative editor for Typst projects (LaTeX later). People edit the same
project live, each compiling it on their own machine; the project is an ordinary git repository
of plain text files, which anyone can also edit with any other tool.

Status: milestones 0 to 7 built, 2026-11-27; see "Where things stand" below.

## Principles

- **The files are the ground truth.** A project is a git repository (or a folder in one). What
  is committed are the `.typ`, `.bib`, image and font files themselves, in the usual layout.
- **Yrs is temporary.** A live session holds the text in a Yrs document, starting from a commit.
  Once its edits are pushed, the Yrs state may be thrown away; the next session starts again from
  the latest commit.
- **One device commits for the session**, the scribe, as in PeerChalk's repository boards
  (PeerChalk `docs/board-files.md`). Others never need git push access to edit live.
- **Git records who wrote what.** The scribe makes one commit per author, with that person as
  the commit's author and itself as committer.
- **Every peer compiles.** Only text travels; each device runs Typst incrementally.
- **The compiler sits behind an interface**, so that LaTeX can be added later.

## What is reused

| From | What |
|---|---|
| p2p-discovery-connect (p2pdc) | Discovery (OpenDHT, Nostr, MQTT, PeerJS), authenticated WebRTC connections, TURN |
| PeerChalk `src/sync/` | The message framing, message parts, hello and protocol versions, live datagrams (cursors) |
| PeerChalk `src/library/` | User and device identities, linked devices, signed access log, invite codes, backups |
| PeerChalk repo boards | Scribe election (`electScribe`), `RepoStatus`/`RepoPushed`, pushing with retry and no force, git plumbing only, pending edits per device |
| PeerChalk build | CMake presets, Rust crates as static libraries (desktop) and WebAssembly workers (browser), Emscripten setup, release workflow |
| Typst | `typst` (compiling through a `World`), `typst-syntax` (incremental reparsing, highlighting), `typst-ide` (completion, tooltips, jumps), `typst-svg`/`typst-render`/`typst-pdf` |

To start, PeerType copies the PeerChalk modules it needs, recording the commit they came from.
Once both apps have settled, the shared parts can move into a library of their own; doing that
first would hold up both.

## Architecture

- **The app:** C++ and Qt Quick, like PeerChalk: a file tree, a code editor, the preview, the
  diagnostics, people and the session's state. The project document, sync, sessions and git
  are all C++, with Yrs through its C API (`libyrs`), as in PeerChalk.
- **Typst engine (Rust, one small crate, `peertype-typst`):** Typst is a Rust library, so this
  part has to be Rust. The crate wraps it behind a small C API: set a file's text or apply an
  edit, compile, get pages as SVG and diagnostics, ask for completions. Nothing else is Rust.
  Panics unwind and become errors, as in PeerChalk's math engine.
- **Git (desktop):** the `git` program, through plumbing (`hash-object`, `mktree`,
  `commit-tree`, `update-ref`, `merge-file`). The checkout, index
  and current branch are never touched by sessions.
- **Desktop first.** A browser build, later and optional, would be the same Qt app compiled with
  Qt for WebAssembly, as PeerChalk's is, not a separate web app. Its peers could edit live but not
  push (`canPush` false); a desktop peer would be the scribe.

## The project document

One Yrs document per session:

- `files`: a map from path to a `Y.Text`, for every text file Typst may read. Binary files are
  not in it; peers read them from the commit (and fetch them from each other if missing, as
  PeerChalk's blobs).
- `base`: the commit the session's text started from (or was last merged with).
- `clients`: for each device, the Yrs client ids it uses.
- `deletions`: for each device, a log of what it deleted (a Yrs delete set per transaction).
  Yrs does not record who deleted what; this does (like Yjs's PermanentUserData).

**Starting from a commit, deterministically.** The starting state is built with a fixed client id
derived from the commit hash, inserting the files in path order. Every peer that starts from the
same commit builds the same bytes, so peers agree without exchanging the start. Their own edits use
random client ids. A peer that joins a running session takes the session's state instead; its
differences from it, if any, are handled as external changes (below).

The document keeps deleted content (`skip_gc`) until the next push, so that earlier states can
still be rendered.

## Compiling

The Typst crate implements Typst's `World` over texts the app hands it: the app passes each
file's text, and then each Yrs change to a file as a range edit, which becomes
`Source::edit(range, text)`; binary files come from the commit. Each edit is applied incrementally,
so Typst reparses only what changed, and its memoization (comemo) reuses the rest. Compiling runs
off the interface thread, a short while after typing stops, and is dropped when a newer edit
arrives.

- **Preview:** each page rasterized by Typst itself (`typst-render`) at the current zoom and
  shown as a Qt texture. Only visible pages whose frame hash changed are re-rasterized (frames
  cache their hash); glyphs and images are memoized by `typst-render` itself. While zooming,
  the old textures are scaled until the new ones are ready. Qt's SVG support is too limited
  for Typst's SVG output.
- **Diagnostics:** errors and warnings mapped back to positions in the editor.
- **Fonts:** Typst's bundled fonts (`typst-assets`) everywhere; system fonts on desktops.
- **Packages (`@preview/...`):** downloaded once into a cache, and passed between peers like
  binary files, so that everyone compiles the same thing and offline peers still can.

## Committing

### The scribe

As in PeerChalk: among the connected devices whose user is a member and that can push, the one with
the lowest device key. Every device computes it; there is no vote. Two scribes for a moment only
make extra commits, which merge.

### Autosave: the live branch

About every 30 seconds while there are edits, the scribe commits the session's text to
`peertype/live/<branch>`, with the session's authors as `Co-authored-by:` trailers. It pushes that
branch so that nothing is lost if every device goes away. Each device also keeps its own pending
edits under `.git/peertype/pending/`, so a crash loses nothing.

### Save and push

When the text has not changed for a minute, or someone presses Save & push (`Ctrl+S`), the scribe
squashes everything since the last push into the real branch, as one commit per author:

1. Order the authors since the last push, A₁ … Aₖ (by their first edit).
2. Commit *i* holds the text with the changes of A₁ … Aᵢ only: a character is in it if it was
   in the base or was inserted by one of them, and none of them deleted it. In Yrs terms this is
   the text at a snapshot whose state vector has the full clocks of A₁ … Aᵢ's client ids (and the
   base's), and whose delete set is the union of their deletions. The C API renders it with
   `ytransaction_encode_state_from_snapshot_v1` into a fresh document, whose texts are read.
3. The last commit is exactly the session's text. Each commit's author is that person (name and
   email from their profile); the committer is the scribe.

Every character first appears in its own author's commit, however the edits were interleaved, so
`git log --author` and `git blame` are right (blame by line: a word added into someone else's line
makes the line the adder's).

Then the scribe pushes (fetching and merging first if needed, retrying, never forcing), resets the
live branch to the new tip, and announces `RepoPushed` with the commit and the state vector it
covers. With a scribe present, `Ctrl+S` on another device asks the scribe; without one, the device
pushes itself if it can.

### Changes from outside

When the remote branch moved (someone pushed from another editor), the scribe merges per file:
base, the session's text and the remote, with `git merge-file`. It applies the difference between
the session's text and the result to the live document as ordinary edits, so everyone sees them
arrive, and makes the merge commit with both parents; `base` moves forward. Overlapping changes
become git's conflict markers in the live text, to be resolved by the people in the session. A
peer's unpushed local commits, and offline edits, are merged the same way.

### Leaving and being alone

A device answers for its own client ids: before leaving, it checks that a `RepoPushed` covers
them; if not, it asks the scribe to push and waits a little, then pushes itself if it can, and
otherwise keeps them pending. Alone, a device is its own scribe. Pending edits are kept with their
base commit and their attribution, and are handed over or committed at the next opportunity.

## Who may join

To be decided in milestone 4. The recommendation: keep PeerChalk's signed access log and a network
secret sealed to members' keys, stored on a side branch (`peertype-access`) of the repository, so
that sessions can include people without push access and names in a session are verified. Push
access stays git's business. The simpler alternative, anyone who can read the repository can join,
gives up both.

Attribution is as honest as the members: a device announces its own client ids over its
authenticated connection, and peers accept items with a client id only from the device that
announced it.

## Risks to check first

- **Deterministic start:** two Yrs documents built the same way give the same encoded state.
- **Snapshot rendering with a filtered state vector:** such a state vector is not causally closed
  (an author may have inserted inside another's text), and Yrs may refuse it. To be shown by a
  test, including deletions of base text. If it fails, the fallback is to rebuild each commit's
  text from the items in their document order, which needs the item ids the C API exposes in
  `ytext_chunks`, or a few lines of Rust over Yrs.
- **Large projects:** PeerChalk limits texts to 64k units; PeerType needs no such limit, so
  catch-up must go in parts (PeerChalk's message parts) and be measured on a book-sized project.

## Milestones

0. **Skeleton.** The repository, CMake presets, pinned p2pdc, Yrs and Rust toolchain, the Typst
   crate building as a static library, a Qt window that opens, CI for Linux.
1. **Spikes** for the risks above, as C++ tests against `libyrs`: deterministic start, snapshot
   rendering by author set.
2. **Typst crate: compiling.** `World` over in-memory files, incremental edits, SVG pages, diagnostics,
   fonts, the package cache; the C API; tests.
3. **One person, one folder.** Open a folder in a git checkout: file tree, editor with Typst
   highlighting, live preview, errors, completion (`typst-ide`); saving writes the files.
4. **Live sessions.** The project document and its deterministic start; sync over p2pdc with
   PeerChalk's messages; cursors and selections; identities, invites and access (decision above).
5. **The scribe and autosave.** Election, `RepoStatus`/`RepoPushed`, the live branch through
   plumbing, pending edits per device, leaving cleanly.
6. **Save and push.** Deletion logs, per-author squash commits, the minute of quiet, `Ctrl+S`.
7. **Changes from outside.** Fetching, three-way merge into the live text, conflict markers.
8. **Packaging and release.** AppImage and Flatpak as PeerChalk, then macOS and Windows.
9. **Browser build (optional).** The Qt app through Qt for WebAssembly, editing live with a desktop
   scribe.

## Where things stand

Milestones 0 to 7 are built and tested (50 C++ tests, 30 Rust tests), including two devices in a
session against a local DHT: they edit together, the scribe pushes one commit per author, the
other device follows, and a commit pushed from outside is merged into both live documents.

Where the build differs from the plan, or stops short of it:

- **Who may join** (milestone 4) is, for now, whoever holds the session's invite code: a random
  secret kept per project folder in the data folder, never in the repository. PeerChalk's signed
  access log is still the recommendation and is not built.
- **Attribution renders with the full state vector**: a stage's snapshot keeps every client's
  clock and counts the other authors' insertions as deleted, rather than leaving their clients
  out. Yrs then never meets an item whose neighbours are missing (spiked in milestone 1).
- **Merges with the remote** are made by a client of their own, which the new snapshot covers, so
  incoming changes are never attributed to anyone in the session.
- **Peers on another commit** are listed but not synced; they need to pull (or push) and reopen.
  Merging their text in on joining is not built.
- **Pending edits** are not kept as Yrs state: every device writes the texts to its folder at
  each autosave, and on reopening the working tree's difference from the commit counts as its
  own edits. After a crash, edits others made that this device had not pushed would be
  attributed to it.
- **Only text files** go into commits. New binary files (images added while open) must be
  committed by hand.
- **Undo** in the editor is Qt's own and also undoes changes peers made.
- **The live branch** is pushed with force: it is a safety net, not history.
- **Leaving**: on quitting, a device saves and gives the scribe up to 15 seconds to push
  (Settings can turn this off).
- **Cursors on the pages** are placed by the engine from the latest compile: every glyph Typst
  lays out keeps the syntax node and byte it came from, so a source position maps to a glyph
  edge, a baseline and the font's height (`engine/src/caret.rs`). A place that shows nothing
  (code) stands, faded, at the nearest text. Each compile keeps the sources it compiled, so the
  carets match its pages while newer edits wait. Inside an equation the caret goes to the
  visible glyph edge nearest in the source (`engine/src/math_caret.rs`): glyphs may stand for a
  whole expression (`times.big.o`) and much of math's syntax draws nothing, so only opening
  syntax (`(`, `"`, `_`, `^`) between the cursor and a glyph joins it to that glyph, only
  closing syntax to the one before, and big operators get carets as tall as their glyphs. A selection is drawn like an editor's, not
  glyph by glyph: from its start to the text's right edge, the full width of the text down to
  its last line, and that line to its end (`engine/src/selection.rs`). A click or drag on a page
  finds the nearest source position from the same glyph boxes (`engine/src/hit.rs`); a drag
  that crosses into another file selects nothing.
- **The active side**: the source and the pages share one cursor; keystrokes go through the
  editor either way, so editing on the pages is editing the source. Up and Down with the pages
  active find the source position a line of the pages away. The **source lens** shows an
  equation's source under it (`engine/src/equation.rs` finds the equation); its edits replace
  the equation's text in one edit, so no compile sees it half replaced. Display math splits the
  page picture around a gap for it (two `ShaderEffectSource`s of one picture). While the latest
  compile fails, the pages are an older text's, so the lens stays put and my cursor there hides.
- **Formatting** works on the source with Typst's own parser (`engine/src/format*.rs`): the
  styles at the cursor come from the syntax nodes around it, and a command either takes off the
  style it is in (markup or function form) or wraps the selection, using markup where Typst has
  it and it works there (not inside a word or across paragraphs) and functions otherwise. The
  edit is applied in one go, so no compile sees half of it.
- **Commits PeerType makes** end with the trailer `Pushed-with: PeerType`, so the history can group
  a scribe's push even when the scribe's own commit has the same author and committer.

The interface follows the "Paper" mockups of 2026-11-27: the main window with the author margin,
History, Share, the Save and push popover, conflict cards, the welcome screen, the command palette
and outline, and Settings.

## Future features

- **Our own renderer:** drawing Typst's frames directly with Qt's scene graph (text, shapes,
  images) instead of rasterizing pages, so that zooming stays sharp without redrawing. Still per
  page, with the same frame-hash check.

Each milestone ends with its tests passing and the app usable at that stage. An end-to-end test,
from milestone 5 on, runs two instances on two clones of a bare repository and checks that both
see each other's edits, and that the branch then holds them as one commit per author.
