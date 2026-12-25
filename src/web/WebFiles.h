// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtCore/QString>

#include <functional>

// Browser-only file access (WebAssembly). The sandbox has no native file
// dialogs, only an in-memory filesystem, so files are copied into it on open
// and offered as downloads on save. This lets the path-based loaders and savers
// used by the other platforms work unchanged.
namespace WebFiles {

// Shows the browser file picker. Must be called from a user gesture. The
// callback receives the path of the in-memory copy, from the Qt event loop; it
// is not called if the user cancels. The filter is only a hint: Android browsers
// show all files.
void open(const QString& nameFilter, std::function<void(const QString& path)> onOpened);

// Path to write to before calling download().
QString temporaryPath(const QString& fileName);

// Offers a file of the in-memory filesystem as a browser download.
bool download(const QString& path);

// Makes the browser ask for confirmation before leaving the page.
void setUnsavedChanges(bool unsaved);

} // namespace WebFiles
