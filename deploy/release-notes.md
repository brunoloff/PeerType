A collaborative editor for [Typst](https://typst.app) documents: people edit the same project
live, peer to peer, each compiling it on their own computer, while the project stays an
ordinary git repository of plain text files.

## New in 0.1.1

- The AppImage updates itself: when a newer release is out, the welcome screen (and Help →
  About) offers to update. It downloads the new AppImage, checks it, puts it beside the old
  one, points your launcher at it and restarts into it.
- The version is shown on the welcome screen and in About.

## 0.1.0

The first release. It includes:

- A source editor with Typst colouring and completion, and live pages, recompiled as you type
  and redrawn only where they changed.
- Editing on the pages as in a word processor: the cursor, selections, the keys and the mouse
  work there too, with small cards for equations, links, references, citations, figures,
  tables, footnotes, labels and the settings of any function call.
- A formatting toolbar, an outline, project search, a command palette (Ctrl+K), and a file tree.
- Live sessions with others (Share), their cursors and selections in their colours, and one
  commit per author when the session's text is pushed; history with diffs and previews.
- Three layouts: side by side, one side at a time, or the pages in a window of their own.

Linux only for now, as an AppImage: download it, make it executable
(`chmod +x PeerType-@VERSION@-x86_64.AppImage`) and run it. Later versions arrive through the
app itself.
