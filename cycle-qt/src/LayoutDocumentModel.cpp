#include "LayoutDocumentModel.h"

namespace CycleQt {

LayoutDocumentModel::LayoutDocumentModel(CycleLayoutDocument& document, QObject* parent) :
        QObject    (parent)
    ,   m_document (&document) {
}

}
