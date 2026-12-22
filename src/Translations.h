#pragma once

class QCoreApplication;

// Installs the Qt and application translators matching the system locale.
// English is the source language, so no translator is needed for it.
void installTranslations(QCoreApplication& app);
