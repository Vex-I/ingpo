# Ingpo - A Personal Information Dashboard TUI

![Demo](./docs/demo.png)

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

To build and install it in one go, run
```
./install.sh              # into ~/.local, no root needed
./install.sh /usr/local   # system-wide, asks for sudo
```
which puts `ingpo` in `<prefix>/bin` and the docs in `<prefix>/share/doc/ingpo`.
Make sure `<prefix>/bin` is on your `PATH`. To remove it again, run
`cmake --build build --target uninstall`.

Or do the steps yourself:
```
cmake -S . -B build
cmake --build build
cmake --install build --prefix ~/.local
```

## Usage
See [usage](docs/usage.md) for complete reference.

To start the program, simply run
```
ingpo
```
or `./build/ingpo` without installing.

### Planned Implementation
- [ ] Additional Panels 
    - [x] Events
    - [x] System 
    - [x] Github commits
    - [ ] Timer
- [x] Google Calendar Integration
