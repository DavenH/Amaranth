#pragma once

#include <QObject>

#include <App/CycleLayoutDocument.h>

namespace CycleQt {

// Typed QML lifetime boundary only. The shared document remains the ratio owner.
class LayoutDocumentModel : public QObject {
    Q_OBJECT

public:
    explicit LayoutDocumentModel(CycleLayoutDocument& document, QObject* parent = nullptr);
    CycleLayoutDocument* document() const { return m_document.get(); }

private:
    juce::WeakReference<CycleLayoutDocument> m_document;
};

}
