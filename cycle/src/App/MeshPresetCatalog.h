#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

#include "JuceHeader.h"

class Directories;
class Mesh;
class EnvelopeMesh;

struct MeshPresetCatalogRoots {
    juce::String repository;
    juce::String installed;
    juce::String user;
};

MeshPresetCatalogRoots meshPresetCatalogRoots(const Directories& directories, const juce::String& folder);

struct MeshPresetCatalogItem {
    enum class Kind { Entry, Separator, Category };
    Kind kind { Kind::Entry };
    int id {};
    juce::String label;
    std::vector<MeshPresetCatalogItem> children;
};

// Original eager mesh-preset discovery and decoding, independent of popup widgets
// and live source slots. End a borrowed live preview before clearing this owner.
template<class MeshType>
class MeshPresetCatalog final {
public:
    using Roots = MeshPresetCatalogRoots;
    using Item = MeshPresetCatalogItem;

    struct MeshDeleter {
        void operator()(MeshType* mesh) const;
    };
    using OwnedMesh = std::unique_ptr<MeshType, MeshDeleter>;
    // Allocate the filename-derived object; this catalog retains codec and reset order.
    using Factory = std::function<OwnedMesh(const juce::String& name)>;

    struct Entry {
        int id {};
        juce::File file;
        juce::String label;
        OwnedMesh preview;
    };

    struct Directory {
        // Original addFilesInDirectory returns true for matching files even
        // when decoding rejects all of them; category separators retain it.
        bool filesFound {};
        std::vector<Item> items;
    };

    struct Counts {
        std::size_t opens {};
        std::size_t fileReads {};
        std::size_t decodedMeshes {};
    };

    explicit MeshPresetCatalog(juce::String extension = {}, bool updateVersion = false, Factory factory = {});
    void open(const Roots& roots, juce::String extension, bool updateVersion = false);
    Directory appendDirectory(const juce::File& directory);
    void clear();
    const std::vector<Item>& items() const { return rootItems; }
    const std::vector<Entry>& entries() const { return meshes; }
    const Entry* find(int id) const;
    MeshType* preview(int id) const;
    // Commit rereads one selected file, preserving the original fresh-decode
    // behavior rather than cloning or transferring the hover candidate.
    OwnedMesh readSelection(int id);
    const Counts& counts() const { return work; }

private:
    OwnedMesh decode(const juce::File& file);

    std::vector<Entry> meshes;
    std::vector<Item> rootItems;
    juce::String extension;
    bool updateVersion {};
    const Factory factory;
    Counts work;
};

extern template class MeshPresetCatalog<Mesh>;
extern template class MeshPresetCatalog<EnvelopeMesh>;
