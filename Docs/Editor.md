# Editor keys and file handling

What the editor's panels do with the keyboard and the clipboard. A key acts on the panel that has
focus; none of them acts while a text field has the keyboard.

## Hierarchy

| Key | Does |
|---|---|
| F2 | Renames the selected entity in its row (one selected). Enter or a click away keeps the name, Escape cancels. A name another entity has becomes the next free one (`Grunt 1`), with a warning in the log |
| Ctrl+C / Ctrl+X / Ctrl+V / Ctrl+D | Copy, cut, paste, duplicate the selection |
| Delete | Deletes the selection |
| Ctrl+Z / Ctrl+Y | Undo, redo (a rename is one step) |

The row's right-click menu has the same entries. Automation renames with `entity.rename`.

## Log

| Key | Does |
|---|---|
| Click / Shift+click / Ctrl+click | Selects a line / the shown lines from the last clicked one / adds or removes one |
| Ctrl+C | Copies the selected lines, one per line: `HH:MM:SS level Category Message` |
| Ctrl+A | Selects every shown line |

The right-click menu also has **Copy All Shown**. A filter change keeps only the selected lines still
shown. The command line under the lines copies and pastes its own text as any text field does.
