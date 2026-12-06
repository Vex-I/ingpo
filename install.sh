#!/bin/sh
# Builds ingpo and installs it.
#
#   ./install.sh              installs into ~/.local (no root needed)
#   ./install.sh /usr/local   installs system-wide, asking for sudo if needed
#
# To remove it again: cmake --build build --target uninstall
set -e

prefix="${1:-$HOME/.local}"
cd "$(dirname "$0")"

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix"
cmake --build build --parallel

# Only the copying needs root, so the build folder stays yours
if mkdir -p "$prefix/bin" 2>/dev/null && [ -w "$prefix/bin" ]; then
    cmake --install build
else
    sudo cmake --install build
fi

case ":$PATH:" in
    *":$prefix/bin:"*) echo "Installed. Run: ingpo" ;;
    *) echo "Installed to $prefix/bin/ingpo, which is not on your PATH."
       echo "Add this to your shell's config: export PATH=\"$prefix/bin:\$PATH\"" ;;
esac
