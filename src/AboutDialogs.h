// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QWidget;

// Window-modal and non-blocking: they return as soon as the dialog is shown,
// which deletes itself when closed.
void showAboutDialog(QWidget* parent);
void showThirdPartyDialog(QWidget* parent);
