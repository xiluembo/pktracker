#include "MidiImportWizard.h"
#include "Translations.h"

#include <QtWidgets/QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    installTranslations(app);
    MidiImportWizard wizard;
    wizard.show();
    return app.exec();
}
