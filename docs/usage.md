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
