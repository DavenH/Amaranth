#include "UI/SampleLibrary.h"

namespace Daw {

using namespace juce;

static File defaultSamples() {
  #if JUCE_MAC
    auto apps = File::getSpecialLocation(File::globalApplicationsDirectory)
            .findChildFiles(File::findDirectories, false, "FL Studio*.app");
    apps.sort();
    for (int i = apps.size() - 1; i >= 0; --i) {
        auto packs = apps[i].getChildFile("Contents/Resources/FL/Data/Patches/Packs");
        if (packs.isDirectory()) {
            return packs;
        }
    }
  #endif
    return {};
}

SampleLibrary::SampleLibrary(const File& preferences) : settings(preferences) {
    const auto data = JSON::parse(settings);
    if (auto* paths = data["favorites"].getArray()) {
        for (const auto& path : *paths) {
            if (File::isAbsolutePath(path.toString())) {
                stars.emplace(path.toString());
            }
        }
    }
    const String path = data["folder"];
    folder = File::isAbsolutePath(path) ? File(path) : defaultSamples();
    scan(folder);
}

void SampleLibrary::save() const {
    Array<var> favorites;
    for (const auto& file : stars) {
        favorites.add(file.getFullPathName());
    }
    settings.getParentDirectory().createDirectory();
    settings.replaceWithText(JSON::toString(object({ { "folder", folder.getFullPathName() }, { "favorites", favorites } })));
}

void SampleLibrary::favorite(const File& file) {
    if (!stars.erase(file)) {
        stars.insert(file);
    }
    save();
}

bool SampleLibrary::updateProject(Tree project) {
    std::set<File> current;
    for (auto track : project) {
        for (auto clip : track) {
            if (isAudioClip(clip)) {
                current.emplace(clip["audioPath"].toString());
            }
        }
    }
    if (current == projectFiles) {
        return false;
    }
    projectFiles.swap(current);
    return true;
}

static SampleLibrary::Entry entryFor(const File& file, const String& folder) {
    return { file, folder, (file.getFileName() + " " + folder).toLowerCase() };
}

static bool byName(const SampleLibrary::Entry& a, const SampleLibrary::Entry& b) {
    return a.file.getFileName().compareNatural(b.file.getFileName()) < 0;
}

void SampleLibrary::scan(File directory) {
    const bool remember = folder != directory;
    folder = directory;
    entries.clear();
    scopes.clear();
    pending.reset();
    probing.reset();
    formats.clear();
    if (folder == File()) {
        return;
    }
    if (remember) {
        save();
    }
    pending = std::make_shared<Index>();
    worker.addJob([directory, job = std::weak_ptr<Index>(pending)] {
        Index index;
        std::set<String> paths;
        for (const auto& item : RangedDirectoryIterator(directory, true, AudioAsset::extensions,
                File::findFiles | File::ignoreHiddenFiles, File::FollowSymlinks::no)) {
            if (job.expired() || Thread::currentThreadShouldExit()) {
                return;
            }
            const auto file = item.getFile();
            auto parent = file.getParentDirectory();
            const auto path = parent == directory ? String() : parent.getRelativePathFrom(directory);
            index.entries.push_back(entryFor(file, path));
            while (parent != directory && parent.isAChildOf(directory)
                    && paths.insert(parent.getRelativePathFrom(directory)).second) {
                parent = parent.getParentDirectory();
            }
        }
        for (const auto& path : paths) {
            index.folders.add(path);
        }
        index.folders.sortNatural();
        std::sort(index.entries.begin(), index.entries.end(), byName);
        if (auto work = job.lock()) {
            work->entries.swap(index.entries);
            work->folders.swapWith(index.folders);
            work->complete = true;
        }
    });
}

bool SampleLibrary::publish() {
    if (!pending || !pending->complete) {
        return false;
    }
    entries.swap(pending->entries);
    scopes.swapWith(pending->folders);
    pending.reset();
    return true;
}

bool SampleLibrary::updateFormats(int first, int count) {
    if (probing) {
        if (!probing->complete) {
            return false;
        }
        formats.merge(probing->values);
        probing.reset();
        return true;
    }
    const int end = jmin((int) matches.size(), first + count);
    for (int i = jmax(0, first); i < end; ++i) {
        const auto& file = matches[i].file;
        if (!formats.count(file)) {
            if (!probing) {
                probing = std::make_shared<Formats>();
            }
            probing->values.emplace(file, String());
        }
    }
    if (probing) {
        worker.addJob([batch = probing] {
            for (auto& [file, format] : batch->values) {
                format = AudioAsset::formatName(file);
            }
            batch->complete = true;
        });
    }
    return false;
}

String SampleLibrary::format(const File& file) const {
    const auto it = formats.find(file);
    return it == formats.end() ? String() : it->second;
}

String SampleLibrary::name(const File& file) const {
    const auto stem = file.getFileNameWithoutExtension();
    // FL Studio packs append an undelimited codec tag to some numbered takes.
    if (file.hasFileExtension("wav") && stem.endsWithIgnoreCase("ogg")) {
        const auto base = stem.dropLastCharacters(3);
        if (base.endsWithChar('.')) {
            return base.dropLastCharacters(1);
        }
        if (base.endsWithChar(')') || CharacterFunctions::isDigit(base.getLastCharacter())
                || (base.length() > 1 && CharacterFunctions::isDigit(base[base.length() - 2]))) {
            return base;
        }
    }
    return stem;
}

void SampleLibrary::filter(int scope, const String& query) {
    matches.clear();
    const auto words = StringArray::fromTokens(query.toLowerCase(), true);
    auto include = [&](const Entry& item) {
        if (std::all_of(words.begin(), words.end(), [&](const String& word) { return item.search.contains(word); })) {
            matches.push_back(item);
        }
    };
    if (scope == 1 || scope == 2) {
        for (const auto& file : scope == 1 ? stars : projectFiles) {
            include(entryFor(file, file.getParentDirectory().getFileName()));
        }
        std::sort(matches.begin(), matches.end(), byName);
        return;
    }
    const auto path = scope >= 3 ? scopes[scope - 3] : String();
    const auto prefix = path + File::getSeparatorString();
    for (const auto& item : entries) {
        if (scope <= 0 || item.folder == path || item.folder.startsWith(prefix)) {
            include(item);
        }
    }
}

}
