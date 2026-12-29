// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "web/WebPage.h"

#include <cstdlib>

#include <emscripten.h>

EM_JS_DEPS(pktracks_web_page, "$stringToNewUTF8");

EM_JS(char*, pktracks_page_fragment, (), {
    return stringToNewUTF8(window.location.hash);
});

EM_JS(char*, pktracks_site_url, (), {
    const url = new URL("../", window.location.href);
    return stringToNewUTF8(url.origin + url.pathname);
});

EM_JS(void, pktracks_reload_on_new_fragment, (), {
    window.addEventListener("hashchange", () => window.location.reload());
});

namespace {

QString takeString(char* utf8)
{
    const QString text = QString::fromUtf8(utf8);
    std::free(utf8);
    return text;
}

} // namespace

namespace WebPage {

QString fragment()
{
    return takeString(pktracks_page_fragment());
}

QString siteUrl()
{
    return takeString(pktracks_site_url());
}

void reloadOnNewFragment()
{
    pktracks_reload_on_new_fragment();
}

} // namespace WebPage
