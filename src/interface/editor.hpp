#pragma once

#include <string>

// This is not an editor. It starts the user's own one (such as nvim) on a file,
// using $VISUAL, or $EDITOR, or vi, and waits until it is closed.
// The dashboard is put away meanwhile. Returns false if the editor couldn't be
// started or reported an error.
bool openInEditor(const std::string& path);
