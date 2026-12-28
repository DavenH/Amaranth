#include <App/SingletonRepo.h>

#include "LayerSelectionClient.h"

LayerSelectionClient::LayerSelectionClient(SingletonRepo* repo) : selectionRepo(repo) {
}

void LayerSelectionClient::selectLayer(int index) {
    selectionRepo->get<MeshLibrary>("MeshLibrary").setCurrentIndex(getLayerType(), index);
}
