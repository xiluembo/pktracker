// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QCoreApplication;

// Installs the Qt and application translators matching the system locale.
// English is the source language, so no translator is needed for it.
void installTranslations(QCoreApplication& app);
