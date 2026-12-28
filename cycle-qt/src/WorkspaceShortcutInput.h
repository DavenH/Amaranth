#pragma once

#include <QObject>

namespace CycleQt {

// Stateless toolkit key translation; Main delegates intents to existing owners.
class WorkspaceShortcutInput : public QObject {
    Q_OBJECT

public:
    explicit WorkspaceShortcutInput(QObject* parent = nullptr);
    Q_INVOKABLE bool handleKey(int key, int modifiers);

Q_SIGNALS:
    void spectrumDomainToggleRequested();
    void spectrumModeRequested(int mode);
    void effectsRequested();
    void waveformRequested();
};

}
