# Editor keys and file handling

What the editor's panels do with the keyboard and the clipboard. A key acts on the panel that has
focus; none of them acts while a text field has the keyboard.

## Resource Browser

One file or folder is selected at a time (a click; a double-click opens a folder or an asset). Only the
project's assets change: the **Engine** and **Editor** roots are read-only, though their files can be
copied into the project.

| Key | Does |
|---|---|
| F2 | Renames the selected file or folder in place. A file's extension is kept: only the name before it is typed. The field turns red, with the reason as its tooltip, while the name is taken or Windows refuses it (`\ / : * ? " < > \|`, a trailing dot or space, `CON`, `NUL`...). Enter or a click away renames, Escape cancels |
| Delete | Sends the selected file or folder to the Recycle Bin (the trash on Linux and macOS), after a question that lists the files still naming it |
| Ctrl+C / Ctrl+X | Copies / cuts the selected file (a folder can be cut, not copied) |
| Ctrl+V | Pastes into the folder shown (Tiles), or the selected folder or file's folder (Tree, List). A copy takes the file's name, or the next free one (`Grunt 1`), as pasted entities do; a cut is moved, once |
| Ctrl+D | Duplicates the selected file beside itself |

A file or folder dragged onto a folder (a tile, a tree row or a segment of the path above the tiles)
moves there; one from the read-only roots is copied instead. **Panels > Resource Browser 2** opens a
second browser with its own view, folder and selection, to drag files from one folder to another. The
right-click menu has the same entries, greyed where they do not apply, and **New Folder**: a folder
named `New Folder` (or the next free name), selected with its name ready to type. **New Asset** makes
an asset of a class in the folder; **New Asset > UI > UI Canvas** writes `NewUICanvas.opaaxui` (or the
next free name) and opens it in the UI panel. While the editor
plays, files do not change: the keys and menus only log a warning.

### Folder colours

A project folder's right-click menu has **Colour**: eight presets, and **Clear**. The folder is drawn in
that colour (its tile, its tree row). Colours are kept with the project, in
`Editor/Configs/FolderColors.json`, one line per folder: `{ "Levels/Waves": "#D9822B" }`. A renamed or
moved folder keeps its colour (the file is rewritten with the rest of the project's data).

### What a rename or a move changes

Files name each other by path. When a file or folder is renamed or moved, every path naming it is
rewritten in the project's data: levels, maps, prefabs, UI canvases, assets, `Configs/`,
`Editor/Configs/` and the `.opaaxproj`; a config whose file changed is read again (the Config panel
shows the new path). When files name it, or a document has unsaved changes, the
editor asks first: unsaved changes are saved, then the open level, prefab, canvas and asset windows
that named it are reloaded from disk (their undo history is cleared). The move itself is not undone;
rename it back.

Paths written in code are never rewritten: code takes them from data instead
([AssetFormats.md](AssetFormats.md#referencing-assets)). Move files in the editor, not in the
file explorer: a file moved outside the editor leaves every path that named it broken.

Automation does the same without the questions: `file.rename`, `file.move`, `file.copy`, `file.delete`,
`file.references` ([Automation.md](Automation.md)).

## Hierarchy

| Key | Does |
|---|---|
| F2 | Renames the selected entity in its row (one selected). Enter or a click away keeps the name, Escape cancels. A name another entity has becomes the next free one (`Grunt 1`), with a warning in the log |
| Ctrl+C / Ctrl+X / Ctrl+V / Ctrl+D | Copy, cut, paste, duplicate the selection |
| Delete | Deletes the selection |
| Ctrl+Z / Ctrl+Y | Undo, redo (a rename is one step) |

The row's right-click menu has the same entries. Automation renames with `entity.rename`.

## UI panel

The tree's top node is the canvas file's root, as the game mounts it: a new canvas's stretched `Root`
panel, a row prefab's button, a screen's named panel. It is selected, renamed, resized in the preview,
given modifiers and undone like any widget, and the file is written from it as it was loaded. It has
no siblings: duplicate, the move arrows and dragging it do nothing (the log says why), and nothing goes
beside it. What goes to the top level goes under it: **Add** with nothing selected, a drop on it, a
paste with nothing or the root selected.

Deleting the root empties the canvas (as deleting a Godot scene's root does); then **Add** or a paste
makes the new root. A row prefab is made so: New Asset > UI > UI Canvas, delete `Root`, add a
`UIButton`, then its children. A canvas saved empty reads back empty; the game mounts nothing from it
and says so in the log.

**Close** (beside Save), or the panel's own close button, closes the canvas, asking first when it has
unsaved changes; its file is then free to delete or move. While a canvas is open its file cannot be
deleted.

A click on bare space in the tree, or outside the root in the preview, selects nothing: the inspector
then shows the canvas's own field, its reference height.

| Key | Does |
|---|---|
| Ctrl+C / Ctrl+X / Ctrl+V / Ctrl+D | Copy, cut, paste (under the selection), duplicate the selected widget |
| Delete | Deletes the selected widget and its subtree |
| Ctrl+Up / Ctrl+Down | Moves the selected widget among its siblings (its draw order) |
| Arrows over the preview | Nudge the selected widget 1 unit, Shift for 10 |

## Log

| Key | Does |
|---|---|
| Click / Shift+click / Ctrl+click | Selects a line / the shown lines from the last clicked one / adds or removes one |
| Ctrl+C | Copies the selected lines, one per line: `HH:MM:SS level Category Message` |
| Ctrl+A | Selects every shown line |

The right-click menu also has **Copy All Shown**. A filter change keeps only the selected lines still
shown. The command line under the lines copies and pastes its own text as any text field does.
