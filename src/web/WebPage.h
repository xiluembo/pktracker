// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtCore/QString>

// The address of the page the app runs in (WebAssembly only).
namespace WebPage {

QString fragment(); // with its "#", or empty

// Where both interfaces are: see packaging/web/build-site.sh.
QString siteUrl();

// The browser does not load the page again for an address that only differs in the
// fragment, such as another shared map pasted over this one.
void reloadOnNewFragment();

} // namespace WebPage
