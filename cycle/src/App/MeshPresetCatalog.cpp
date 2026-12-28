#include <iterator>
#include <utility>

#include <App/AppConstants.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>

#include "Directories.h"
#include "MeshPresetCatalog.h"

namespace {

using Item = MeshPresetCatalogItem;

void appendItems(std::vector<Item>& destination, std::vector<Item> source) {
    destination.insert(destination.end(), std::make_move_iterator(source.begin()), std::make_move_iterator(source.end()));
}

void appendSeparator(std::vector<Item>& items) {
    // Preserve PopupMenu::addSeparator's stored-row behavior at this data boundary.
    if (!items.empty() && items.back().kind != Item::Kind::Separator) {
        items.push_back({ Item::Kind::Separator, 0, {}, {} });
    }
}

juce::File categoryDirectory(const juce::String& root, const juce::String& category) {
    return root.isEmpty() ? juce::File() : juce::File(root + category);
}

}

MeshPresetCatalogRoots meshPresetCatalogRoots(const Directories& directories, const juce::String& folder) {
    const auto suffix = folder + juce::File::getSeparatorString();
    const auto repository = directories.getRepoMeshDir();
    return { repository.isNotEmpty() ? repository + suffix : juce::String(),
             directories.getMeshDir() + suffix, directories.getUserMeshDir() + suffix };
}

template<class MeshType>
MeshPresetCatalog<MeshType>::MeshPresetCatalog(juce::String extension, bool updateVersion, Factory factory) :
        extension     (std::move(extension))
    ,   updateVersion (updateVersion)
    ,   factory       (std::move(factory)) {
}

template<class MeshType>
void MeshPresetCatalog<MeshType>::MeshDeleter::operator()(MeshType* mesh) const {
    if (mesh != nullptr) {
        mesh->destroy();
        delete mesh;
    }
}

template<class MeshType>
void MeshPresetCatalog<MeshType>::open(const Roots& roots, juce::String fileExtension, bool update) {
    clear();
    extension = std::move(fileExtension);
    updateVersion = update;
    ++work.opens;
    const juce::String rootPaths[] { roots.repository, roots.installed, roots.user };
    juce::Array<juce::File> categories;
    for (const auto& path : rootPaths) {
        juce::File(path).findChildFiles(categories, juce::File::findDirectories, false, "*");
    }
    juce::StringArray uniqueCategories;
    for (const auto& category : categories) {
        uniqueCategories.addIfNotAlreadyThere(category.getFileName());
    }
    uniqueCategories.sort(true);

    for (const auto& path : rootPaths) {
        appendItems(rootItems, appendDirectory(juce::File(path)).items);
    }
    for (const auto& category : uniqueCategories) {
        Item item { Item::Kind::Category, 0, category, {} };
        bool containsAny = false;
        const juce::String categoryRoots[] { roots.user, roots.installed, roots.repository };
        for (std::size_t index = 0; index < std::size(categoryRoots); ++index) {
            auto directory = appendDirectory(categoryDirectory(categoryRoots[index], category));
            containsAny |= directory.filesFound;
            appendItems(item.children, std::move(directory.items));
            if (containsAny && index < std::size(categoryRoots) - 1) {
                appendSeparator(item.children);
            }
        }
        if (containsAny) {
            rootItems.push_back(std::move(item));
        }
    }
}

template<class MeshType>
typename MeshPresetCatalog<MeshType>::Directory MeshPresetCatalog<MeshType>::appendDirectory(const juce::File& directory) {
    Directory result;
    if (!directory.exists()) {
        return result;
    }
    juce::Array<juce::File> files;
    directory.findChildFiles(files, juce::File::findFiles, false, "*." + extension);
    result.filesFound = !files.isEmpty();
    for (const auto& file : files) {
        auto mesh = decode(file);
        if (mesh == nullptr) {
            continue;
        }
        const int id = int(meshes.size()) + 1;
        const auto label = file.getFileNameWithoutExtension();
        meshes.push_back({ id, file, label, std::move(mesh) });
        result.items.push_back({ Item::Kind::Entry, id, label, {} });
    }
    return result;
}

template<class MeshType>
typename MeshPresetCatalog<MeshType>::OwnedMesh MeshPresetCatalog<MeshType>::decode(const juce::File& file) {
    ++work.fileReads;
    std::unique_ptr<juce::InputStream> stream = file.createInputStream();
    jassert(file.existsAsFile() && stream != nullptr);
    if (stream == nullptr) {
        return {};
    }
    juce::GZIPDecompressorInputStream gzipStream(stream.get(), false);
    juce::XmlDocument document(gzipStream.readEntireStreamAsString());
    const auto element = document.getDocumentElement();
    if (element == nullptr) {
        jassertfalse;
        return {};
    }
    const auto name = file.getFileNameWithoutExtension() + "Mesh";
    auto mesh = factory ? factory(name) : OwnedMesh(new MeshType(name));
    if (mesh == nullptr) {
        return {};
    }
    mesh->readXML(element.get());
    if (updateVersion) {
        mesh->updateToVersion(Constants::MeshFormatVersion);
    }
    for (auto* cube : mesh->getCubes()) {
        cube->resetProperties();
    }
    ++work.decodedMeshes;
    return mesh;
}

template<class MeshType>
void MeshPresetCatalog<MeshType>::clear() {
    rootItems.clear();
    meshes.clear();
}

template<class MeshType>
const typename MeshPresetCatalog<MeshType>::Entry* MeshPresetCatalog<MeshType>::find(int id) const {
    return id > 0 && std::size_t(id) <= meshes.size() ? &meshes[std::size_t(id - 1)] : nullptr;
}

template<class MeshType>
MeshType* MeshPresetCatalog<MeshType>::preview(int id) const {
    const auto* entry = find(id);
    return entry == nullptr ? nullptr : entry->preview.get();
}

template<class MeshType>
typename MeshPresetCatalog<MeshType>::OwnedMesh MeshPresetCatalog<MeshType>::readSelection(int id) {
    const auto* entry = find(id);
    return entry == nullptr ? OwnedMesh() : decode(entry->file);
}

template class MeshPresetCatalog<Mesh>;
template class MeshPresetCatalog<EnvelopeMesh>;
