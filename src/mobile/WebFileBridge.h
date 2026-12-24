#pragma once

#include <QtCore/QObject>

class MidiImportController;
class PlannerSession;

// File actions of the QML UI in the browser, where FileDialog cannot reach the
// user's files.
class WebFileBridge : public QObject {
    Q_OBJECT

public:
    WebFileBridge(PlannerSession* session, MidiImportController* midiImport, QObject* parent = nullptr);

    Q_INVOKABLE void openLayout();
    Q_INVOKABLE void saveLayout();
    Q_INVOKABLE void openMidi();

signals:
    void midiLoaded();

private:
    PlannerSession* m_session;
    MidiImportController* m_midiImport;
};
