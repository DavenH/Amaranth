#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Util/Util.h>

#include "../MeshPresetCatalog.h"

namespace {

using Catalog = MeshPresetCatalog<Mesh>;
using Item = MeshPresetCatalogItem;

struct Files {
    Files() : root(juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("cycle-mesh-catalog", {}, false)) {
        REQUIRE(root.createDirectory().wasOk());
    }
    ~Files() { root.deleteRecursively(); }

    juce::File copy(const juce::String& relative, const juce::String& resource = "waveform/quad-saw.mesh") {
        const auto destination = root.getChildFile(relative);
        REQUIRE(destination.getParentDirectory().createDirectory().wasOk());
        const auto source = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/mesh").getChildFile(resource);
        REQUIRE(source.copyFileTo(destination));
        return destination;
    }

    juce::String directory(const juce::String& relative) const {
        return root.getChildFile(relative).getFullPathName() + juce::File::getSeparatorString();
    }

    juce::File root;
};

std::vector<juce::File> directoryFiles(const juce::File& directory) {
    juce::Array<juce::File> files;
    directory.findChildFiles(files, juce::File::findFiles, false, "*.mesh");
    return { files.begin(), files.end() };
}

void requireEntries(const Catalog& catalog, const std::vector<Item>& items, const std::vector<juce::File>& expected) {
    REQUIRE(items.size() == expected.size());
    for (std::size_t index = 0; index < items.size(); ++index) {
        const auto& item = items[index];
        REQUIRE(item.kind == Item::Kind::Entry);
        const auto* entry = catalog.find(item.id);
        REQUIRE(entry != nullptr);
        REQUIRE(entry->file == expected[index]);
        REQUIRE(item.label == expected[index].getFileNameWithoutExtension());
        REQUIRE(entry->preview != nullptr);
    }
}

template<class MeshType>
typename MeshPresetCatalog<MeshType>::OwnedMesh originalDecode(const juce::File& file, bool update) {
    const auto stream = file.createInputStream();
    REQUIRE(stream != nullptr);
    juce::GZIPDecompressorInputStream gzip(stream.get(), false);
    juce::XmlDocument document(gzip.readEntireStreamAsString());
    const auto element = document.getDocumentElement();
    REQUIRE(element != nullptr);
    typename MeshPresetCatalog<MeshType>::OwnedMesh mesh(new MeshType(file.getFileNameWithoutExtension() + "Mesh"));
    REQUIRE(mesh->readXML(element.get()));
    if (update) {
        mesh->updateToVersion(Constants::MeshFormatVersion);
    }
    for (auto* cube : mesh->getCubes()) {
        cube->resetProperties();
    }
    return mesh;
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

}

TEST_CASE("Mesh catalog retains original root ordering category precedence duplicate files and nonrecursive discovery",
          "[cycle][mesh-preset-catalog][discovery]") {
    Files files;
    files.copy("repository/zeta.mesh");
    files.copy("repository/alpha.mesh");
    files.copy("installed/zeta.mesh");
    files.copy("user/local.mesh");
    const auto userCategory = files.copy("user/Alpha/user.mesh");
    const auto installedCategory = files.copy("installed/Alpha/installed.mesh");
    const auto repositoryCategory = files.copy("repository/Alpha/repository.mesh");
    const auto beta = files.copy("repository/beta/only.mesh");
    files.copy("repository/hidden/deeper/not-listed.mesh");
    files.copy("repository/ignored.txt");
    Catalog catalog;
    const MeshPresetCatalogRoots roots {
        files.directory("repository"), files.directory("installed"), files.directory("user") };

    catalog.open(roots, "mesh");

    std::vector<juce::File> rootFiles;
    for (const auto& root : { roots.repository, roots.installed, roots.user }) {
        const auto found = directoryFiles(juce::File(root));
        rootFiles.insert(rootFiles.end(), found.begin(), found.end());
    }
    const auto& rows = catalog.items();
    REQUIRE(rows.size() == rootFiles.size() + 2);
    requireEntries(catalog, { rows.begin(), rows.begin() + rootFiles.size() }, rootFiles);
    const auto& alpha = rows[rootFiles.size()];
    REQUIRE(alpha.kind == Item::Kind::Category);
    REQUIRE(alpha.label == "Alpha");
    REQUIRE(alpha.children.size() == 5);
    requireEntries(catalog, { alpha.children[0], alpha.children[2], alpha.children[4] },
            { userCategory, installedCategory, repositoryCategory });
    REQUIRE(alpha.children[1].kind == Item::Kind::Separator);
    REQUIRE(alpha.children[3].kind == Item::Kind::Separator);
    const auto& last = rows.back();
    REQUIRE(last.kind == Item::Kind::Category);
    REQUIRE(last.label == "beta");
    requireEntries(catalog, last.children, { beta });
    REQUIRE(catalog.entries().size() == 8);
    REQUIRE(catalog.counts().opens == 1);
    REQUIRE(catalog.counts().fileReads == catalog.entries().size());
    REQUIRE(catalog.counts().decodedMeshes == catalog.entries().size());
    const auto reads = catalog.counts().fileReads;
    const auto copies = MeshOperationDiagnostics::counts();
    for (int pass = 0; pass < 100; ++pass) {
        for (const auto& entry : catalog.entries()) {
            REQUIRE(catalog.preview(entry.id) == entry.preview.get());
        }
    }
    REQUIRE(catalog.counts().fileReads == reads);
    requireNoCopies(copies);
}

TEST_CASE("Mesh catalog decodes original gzip XML once for preview then rereads one selected file without cloning",
          "[cycle][mesh-preset-catalog][codec][ownership]") {
    Files files;
    const auto file = files.copy("mesh/candidate.mesh");
    auto annotated = originalDecode<Mesh>(file, false);
    REQUIRE_FALSE(annotated->getCubes().empty());
    for (auto* cube : annotated->getCubes()) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            cube->guideCurveAt(dimension) = 3;
            cube->guideCurveGainAt(dimension) = 0.123f;
        }
    }
    const auto writeLegacy = [&] {
        juce::XmlElement root("MeshPreset");
        annotated->writeXML(&root);
        root.getChildByName("Mesh")->setAttribute("version", 1);
        juce::MemoryOutputStream bytes;
        {
            juce::GZIPCompressorOutputStream gzip(&bytes, 5);
            REQUIRE(gzip.writeText(root.toString(), false, false, nullptr));
        }
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    };
    writeLegacy();
    for (bool update : { false, true }) {
        Catalog catalog("mesh", update);
        const auto directory = catalog.appendDirectory(file.getParentDirectory());
        REQUIRE(directory.filesFound);
        REQUIRE(catalog.entries().size() == 1);
        auto* preview = catalog.preview(1);
        REQUIRE(preview != nullptr);
        const auto original = originalDecode<Mesh>(file, update);
        REQUIRE(preview->equals(*original));
        REQUIRE(preview->getVersion() == (update ? Constants::MeshFormatVersion : 1));
        for (auto* cube : preview->getCubes()) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                REQUIRE(cube->guideCurveAt(dimension) == -1);
                REQUIRE(cube->guideCurveGainAt(dimension) == 0.123f);
            }
        }
        const auto before = catalog.counts();
        const auto replacementFile = juce::File(CYCLE_SOURCE_DIR).getChildFile("content/mesh/waveform/triangle.mesh");
        auto replacement = originalDecode<Mesh>(replacementFile, false);
        REQUIRE(Util::saveXml(file, replacement.get(), "MeshPreset"));
        const auto copies = MeshOperationDiagnostics::counts();

        const auto committed = catalog.readSelection(1);

        REQUIRE(committed != nullptr);
        REQUIRE(committed.get() != preview);
        REQUIRE(catalog.preview(1) == preview);
        REQUIRE_FALSE(committed->equals(*preview));
        REQUIRE(catalog.counts().fileReads == before.fileReads + 1);
        REQUIRE(catalog.counts().decodedMeshes == before.decodedMeshes + 1);
        REQUIRE(catalog.readSelection(0) == nullptr);
        REQUIRE(catalog.readSelection(2) == nullptr);
        REQUIRE(catalog.counts().fileReads == before.fileReads + 1);
        requireNoCopies(copies);
        writeLegacy();
    }
}

TEST_CASE("Envelope mesh catalog retains original authored loop and sustain codec semantics",
          "[cycle][mesh-preset-catalog][envelope]") {
    Files files;
    const auto file = files.copy("envelope/brass-decay.env", "envelope/scratch/brass-decay.env");
    MeshPresetCatalog<EnvelopeMesh> catalog;
    catalog.open({ {}, file.getParentDirectory().getFullPathName() + juce::File::getSeparatorString(), {} }, "env");
    REQUIRE(catalog.entries().size() == 1);
    const auto original = originalDecode<EnvelopeMesh>(file, false);
    const auto* preview = catalog.preview(1);
    REQUIRE(preview != nullptr);
    REQUIRE(preview->equals(*original));
    REQUIRE(preview->loopCubes.size() == original->loopCubes.size());
    REQUIRE(preview->sustainCubes.size() == original->sustainCubes.size());
    const auto committed = catalog.readSelection(1);
    REQUIRE(committed != nullptr);
    REQUIRE(committed.get() != preview);
    REQUIRE(committed->equals(*original));

    std::vector<juce::String> allocatedNames;
    Catalog generic("env", false, [&](const juce::String& name) {
        allocatedNames.push_back(name);
        return Catalog::OwnedMesh(new EnvelopeMesh(name));
    });
    const auto copies = MeshOperationDiagnostics::counts();
    generic.open({ {}, file.getParentDirectory().getFullPathName() + juce::File::getSeparatorString(), {} }, "env");
    REQUIRE(generic.entries().size() == 1);
    const auto* genericPreview = dynamic_cast<EnvelopeMesh*>(generic.preview(1));
    REQUIRE(genericPreview != nullptr);
    REQUIRE(genericPreview->getName() == preview->getName());
    REQUIRE(genericPreview->getName() == original->getName());
    REQUIRE(genericPreview->equals(*preview));
    REQUIRE(genericPreview->equals(*original));
    REQUIRE(generic.counts().fileReads == 1);
    REQUIRE(generic.counts().decodedMeshes == 1);
    REQUIRE(allocatedNames == std::vector<juce::String> { "brass-decayMesh" });
    REQUIRE(generic.preview(1) == genericPreview);
    REQUIRE(generic.counts().fileReads == 1);

    files.copy("envelope/brass-decay.env", "envelope/volume/fast-attack.env");
    const auto replacementOriginal = originalDecode<EnvelopeMesh>(file, false);
    const auto replacementTyped = catalog.readSelection(1);
    REQUIRE(replacementTyped != nullptr);
    const auto replacement = generic.readSelection(1);
    const auto* replacementEnvelope = dynamic_cast<EnvelopeMesh*>(replacement.get());
    REQUIRE(replacementEnvelope != nullptr);
    REQUIRE(replacementEnvelope != genericPreview);
    REQUIRE(replacementEnvelope->getName() == replacementTyped->getName());
    REQUIRE(replacementEnvelope->getName() == replacementOriginal->getName());
    REQUIRE(replacementEnvelope->equals(*replacementTyped));
    REQUIRE(replacementEnvelope->equals(*replacementOriginal));
    REQUIRE_FALSE(replacementEnvelope->equals(*genericPreview));
    REQUIRE(generic.preview(1) == genericPreview);
    REQUIRE(generic.counts().fileReads == 2);
    REQUIRE(generic.counts().decodedMeshes == 2);
    REQUIRE(allocatedNames == std::vector<juce::String> { "brass-decayMesh", "brass-decayMesh" });
    requireNoCopies(copies);
}
