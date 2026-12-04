# Ingpo - A Personal Information Dashboard TUI

Ingpo is a personal information dashboard that runs in your terminal, showing
you your notes, todo list, calendar, recent commits, . An alternative to note
management setup such as neovim. Inspired by `wtfutil/wtf`, but with a `ncurses`
backend.

I'll probably won't be implementing a customizable layout dashboard, since I'm most
likely the only one using this. The code base is already geared towards it
though, so you'd only need to implement the controls. Fork if you want.

## Motivation
I wanted a simple personal dashboard, and I find apps like obsidian just wasn't
minimalist enough. I also don't really want to manage my notes through neovim,
as I want to keep it purely for writing. 

## Setup 

Easiest way to do it is to download the prebuilt binary file on the releases
page and run it from there. To compile, ensure you have `ncurses v6.6` or above
and `nlohmann-json` (`sudo apt install nlohmann-json3-dev` on Debian), and
compile the program using `cmake`. The Todo pane shows your tasks if
[Taskwarrior](https://taskwarrior.org) is installed.

## Usage
See [usage](docs/usage.md) for complete reference.

To start the program, simply run
```
./ingpo
```
You might want to install it properly on your user (I'll make the script later.)

### Planned Implementation
- [ ] Additional Panels 
    - [ ] Battery
    - [ ] Events
    - [ ] System 
    - [ ] Github commits
    - [ ] Github repo status
    - [ ] Timer
- [ ] Google Calendar Integration
