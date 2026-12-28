#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "LayerSelectionClient.h"
#include "LayerSelectorPanel.h"

#include <Definitions.h>

LayerSelectorPanel::LayerSelectorPanel(SingletonRepo* repo, LayerSelectionClient* client) : SelectorPanel(repo),
    client(client) {
}

void LayerSelectorPanel::rowClicked(int row) {
    client->selectLayer(row);
}

void LayerSelectorPanel::selectionChanged() {
    client->layerChanged();
}

int LayerSelectorPanel::getCurrentIndexExternal() {
    return getObj(MeshLibrary).getLayerGroup(client->getLayerType()).current;
}

int LayerSelectorPanel::getSize() {
    return getObj(MeshLibrary).getLayerGroup(client->getLayerType()).size();
}

MeshLibrary::LayerMoveResult LayerSelectorPanel::moveCurrentLayer(bool up) {
    SafePointer<LayerSelectorPanel> safeThis(this);
    auto& library = getObj(MeshLibrary);
    const auto source = library.currentLayerTarget(client->getLayerType());
    const auto destination = library.moveDestination(source, up);
    if (destination.group < 0) {
        return {};
    }
    currentIndex = destination.layer;
    const auto result = library.moveCurrentLayer(source, up);
    if (safeThis == nullptr || !result || !library.isCurrentLayerTarget(result.currentTarget)) {
        return result;
    }
    if (result.status == MeshLibrary::LayerMoveResult::Status::Moved) {
        currentIndex = result.currentTarget.layer;
        repaint();
        client->layerChanged();
    }
    return result;
}
