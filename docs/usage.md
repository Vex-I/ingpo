# Usage

## Panes
| Key | Action |
| --- | --- |
| `Tab` / `Shift-Tab` | Focus the next / previous pane |
| `Ctrl-W`, then `h` `j` `k` `l` or an arrow key | Focus the pane in that direction |
| `0`-`9` | Switch to the panel |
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

## Events
Lists your events for today and the next 60 days, under a heading per day.
Events in progress are green, and today's finished ones are dimmed.

It reads every `.ics` file in `~/.ingpo/calendars`, and downloads the calendar
URLs listed in `~/.ingpo/calendars/urls`, one per line (`#` starts a comment).
Downloads need `curl`, and run in the background every 30 minutes. The last
good copy is kept in `~/.ingpo/calendars/.cache`, so the events stay while you
are offline. Files are reread every 5 minutes.

To show a Google Calendar, open its settings, find *Integrate calendar*, and
copy the *Secret address in iCal format* into the `urls` file. Treat that
address like a password: anyone with it can read the calendar. Google updates
it only every few hours, so new events can take a while to show up.

Repeating events support daily, weekly, monthly and yearly rules with
`INTERVAL`, `COUNT`, `UNTIL`, `BYDAY` and `BYMONTHDAY`, plus skipped and moved
occurrences. A rule using anything else shows only its first occurrence.
Zones are read by their tz database name; others, like Windows zone names, are
read as local time.

| Key | Action |
| --- | --- |
| `j` / `k` or down / up | Scroll down / up |
| `PageDown` / `PageUp` | Scroll by a page |
| `g` / `G` or `Home` / `End` | Go to the top / bottom |
| `r` | Download and reread now |

## Timer

Finished timers are listed under the bar, newest first. The log is kept in
`~/.ingpo/timer_log`, one timer per line: the Unix time it finished, then its
length in seconds. Delete the file to clear the log.

## System
Shows basic system info, read from `/proc` and `/sys` every 30 seconds:

| Row | Meaning |
| --- | --- |
| CPU | Share of CPU time in use since the last update |
| RAM | Memory in use, as `free` counts it |
| Disk | Space used on `/`. The share leaves out the space kept for root, like `df` |
| Battery | Charge and whether it is charging. Hidden without a battery |
| Load | Load average over the last minute |
| Temp | CPU temperature. Hidden without a known sensor |
| Uptime | Time since the system started |

| Key | Action |
| --- | --- |
| `r` | Update now |
