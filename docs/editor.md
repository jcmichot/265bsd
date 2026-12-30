# Editing files on the console

Open a local file from the foreground shell. Use a separate working copy
when editing configuration files. Each editor uses the full screen.

| Editor | Open | Save | Quit |
| --- | --- | --- | --- |
| vi | `vi /note` | Escape, then `:w` and Enter | `:q` and Enter |
| MicroEMACS | `ee /note` or `ue /note` | Ctrl-X then s | Ctrl-X then q |
| Nano | `nano /note` | Ctrl-O then Enter | Ctrl-X |

In vi, press i to insert text and Escape to return to command mode.
In vi and vi0, Space moves one character right in command mode. In insert mode it inserts a space.
Use `:wq` to save and exit or `:q!` to discard edits. Search with / followed
by text and Enter. Use n to repeat a search. In MicroEMACS release Ctrl-X
before pressing the next key. In Nano check the proposed filename before
confirming a write. If a save fails, keep the editor open and choose a
writable path with enough free space. Files stored on a RAM disk disappear
when the system restarts.

### Text editors

`vi`, `ee` and `nano` run on the 80\-column console with 24 rows\. They use X80 executables, V7 paging and auxiliary memory where available\. Each editor accepts up to 256 KiB of text including line endings and holds up to 64 KiB in its private clipboard\. Allow disk space for paging and a complete copy of the file when saving\.

|Command     |Implementation                                                                                           |
|------------|---------------------------------------------------------------------------------------------------------|
|`vi`        |Block selection, Ex ranges and substitutions. Keep `/lib/viblock`, `/lib/viex` and `/lib/vire` installed.|
|`ee` or `ue`|Two hard links to MicroEMACS. Mark a region to copy or cut it.                                           |
|`nano`      |Tiny configuration with line wrapping and file insertion using Ctrl-R.                                   |

Use `vi /smb/note` or `nano /nfs/note` to open a mounted file. Save
changes under a new local name. In vi, `:w /copy` writes a copy while
keeping the current buffer name. For MicroEMACS, copy the file to V7
first if you intend to change it.

Read `/usr/local/265BSD/EDITOR.TXT` on the system\.

#### Compact editor

`vi0` accepts up to 65,536 bytes including line endings\. Positions and EOF use 32 bits\. A gap buffer keeps sequential insertions local\. Four 512\-byte cache pages occupy $B800\-$BFFF\. The editor claims sixteen 8 KiB extents from the extended allocation map while open, with RAMWorks first and swap for the remainder\. Eight extents hold text, eight support one level of copy\-on\-write undo\. A\_CALL programs use the shared extent directory directly because process BRK calls require a scheduled user context\. Saving an existing root V7 file stages the replacement in the same storage class and preserves hard links\. Secondary volumes use direct writes\.

## vi commands

In vi command mode, Ctrl-F moves forward one page and Ctrl-B moves
back one page. A page contains 22 text lines. A numeric prefix repeats
the motion. The editors enable the enhanced character set for inverse
lowercase text and restore the previous display mode on exit.

Use h, j, k and l to move left, down, up and right. Press v to start
a character selection, V for lines or Ctrl-V for a rectangle. Move the
cursor to extend the selection. Press y to copy it, d to cut it and p
to paste. Without a selection, yy copies a line and dd cuts it.

Use :w to write the current file, :q to quit an unchanged buffer and
:q! to discard unsaved changes. Both :wq and :x write the buffer before
exiting. Writing to a new name with :w /copy leaves the original name
and modification flag in place.

## MicroEMACS commands

Ctrl-A and Ctrl-E move to the beginning and end of the line. Ctrl-B
and Ctrl-F move one character. Ctrl-Z and Ctrl-V move one page.
Ctrl-S searches forward and Ctrl-R searches backward. Ctrl-G cancels
a prompt.

Press Escape then a period to set the mark. Move the cursor, then use
Escape w to copy the region, Ctrl-W to cut it or Ctrl-Y to paste.
Ctrl-X Ctrl-X exchanges point and mark. Ctrl-K cuts to the end of the
line. At the end of the line it removes the newline.

## Nano commands

Ctrl-Y and Ctrl-V move by one page. Ctrl-W searches forward. Escape r
starts a replacement and asks for confirmation. Ctrl-R inserts another
file without changing the current document name.

Escape a toggles the mark. Ctrl-K cuts the selected region or the whole
line. Consecutive line cuts accumulate. Ctrl-U pastes at the cursor.
When quitting a changed buffer, answer y to save or n to discard it.
