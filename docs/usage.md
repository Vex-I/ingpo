# Usage

## Panes
| Key | Action |
| --- | --- |
| `Tab` / `Shift-Tab` | Focus the next / previous pane |
| `Ctrl-W`, then `h` `j` `k` `l` or an arrow key | Focus the pane in that direction |
| `q` | Quit |

Every other key goes to the focused pane.

## Calendar
Shows as many months as fit in the pane, up to 12, starting with the chosen one.

| Key | Action |
| --- | --- |
| `h` / `l` | Previous / next month |
| `H` / `L` | Previous / next year |

## Notes
Each file in `~/.ingpo/notes/active` and `~/.ingpo/notes/archive` is a note.
Both folders are created on startup. Hidden files and subfolders are skipped.

| Key | Action |
| --- | --- |
| `h` / `l` or left / right | Switch to the active / archive tab |
| `j` / `k` or down / up | Move down / up |
| `PageDown` / `PageUp` | Move by a page |
| `g` / `G` or `Home` / `End` | Go to the first / last note |
| `Enter` | Open the note in `$VISUAL`, or `$EDITOR`, or `vi` |
| `n` | Create a note in the current tab: type a name, then `Enter` (`Esc` cancels) |
| `m` | Move the selected note to the other tab |
| `d` | Delete the selected note: `y` confirms, any other key cancels |

A new note gets `.md` added to its name if the name has no dot.

## Todo
Shows your pending [Taskwarrior](https://taskwarrior.org) tasks, most urgent
first. It is view only: use the `task` command to change them. The list refreshes
every 10 seconds.

Columns: urgency, priority (or `>` if started), description, project, due date.
Overdue tasks are red. Narrow panes hide the project, then the due date.

| Key | Action |
| --- | --- |
| `j` / `k` or down / up | Move down / up |
| `PageDown` / `PageUp` | Move by a page |
| `g` / `G` or `Home` / `End` | Go to the first / last task |

## GitHub
Shows your GitHub contribution graph for the past month. It reads it through
the [GitHub CLI](https://cli.github.com), so `gh` has to be installed and logged
in (`gh auth login`). It refreshes every 5 minutes, in the background.

| Key | Action |
| --- | --- |
| `r` | Refresh now |

## Clock
Shows the local time and date, the UTC offset and week number, and the time in
other zones. Each zone shows its time, `+1` or `-1` when it is already tomorrow
or still yesterday there, and how far it is from you. Zones outside 09:00 to
17:00 their time are dimmed.

The zones are kept in `~/.ingpo/clocks`, one per line: a zone name from the tz
database, then an optional label. Blank lines and lines starting with `#` are
skipped, but adding or removing a zone in the pane rewrites the file without
them.

```
Asia/Tokyo
America/New_York  NYC office
```

| Key | Action |
| --- | --- |
| `j` / `k` or down / up | Move down / up |
| `g` / `G` or `Home` / `End` | Go to the first / last zone |
| `a` | Add a zone: type its name, like `Asia/Tokyo`, then `Enter` (`Esc` cancels) |
| `d` | Remove the selected zone: `y` confirms, any other key cancels |
