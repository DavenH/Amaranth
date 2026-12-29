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

SampleLibrary::SampleLibrary(const File& preferences, int page) : settings(preferences), pageSize(jmax(1, page)) {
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
            if (isAudioClip(clip) || clip.hasType("kitSample")) {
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
    const auto name = file.getFileName();
    return { file, name, folder, (name + " " + folder).toLowerCase() };
}

static bool byName(const SampleLibrary::Entry& a, const SampleLibrary::Entry& b) {
    return a.name.compareNatural(b.name) < 0;
}

SampleLibrary::~SampleLibrary() {
    cancel();
    query.reset();
}

void SampleLibrary::cancel() {
    if (pending) {
        pending->cancelled = true;
        scanner.addJob([old = std::move(pending)] {});
    }
    cursor.reset();
}

void SampleLibrary::scan(File directory) {
    cancel();
    query.reset();
    probing.reset();
    // Last releases of a large library can take tens of milliseconds.
    worker.addJob([old = std::move(index), rows = std::move(results), cache = std::move(formats)] {});
    index = std::make_shared<Index>();
    if (folder != directory) {
        folder = directory;
        save();
    }
    if (folder != File()) {
        startPage();
    }
}

void SampleLibrary::resume() {
    if (paused()) {
        startPage();
    }
}

void SampleLibrary::startPage() {
    pending = std::make_shared<Scan>();
    pending->next = std::move(cursor);
    const int previous = (int) index->entries.size();
    pending->count = previous;
    scanner.addJob([work = pending, base = index, root = folder, limit = previous + pageSize] {
        work->run(root, *base, limit);
    });
}

void SampleLibrary::Scan::run(const File& directory, const Index& base, int limit) {
    if (cancelled) {
        return;
    }
    if (!next) {
        next = std::make_unique<RangedDirectoryIterator>(directory, true, "*",
                File::findFilesAndDirectories | File::ignoreHiddenFiles, File::FollowSymlinks::no);
    }
    data = std::make_shared<Index>();
    auto& entries = data->entries;
    entries = base.entries;
    std::map<File, int> direct;
    auto& it = *next;
    for (; it != RangedDirectoryIterator(); ++it) {
        if (cancelled) {
            return;
        }
        const auto file = it->getFile();
        if (it->isDirectory() || !AudioAsset::accepts(file)) {
            continue;
        }
        if ((int) entries.size() == limit) {
            break;
        }
        const auto parent = file.getParentDirectory();
        const auto path = parent == directory ? String() : parent.getRelativePathFrom(directory);
        entries.push_back(entryFor(file, path));
        count = (int) entries.size();
        ++direct[parent];
    }
    if (it == RangedDirectoryIterator()) {
        next.reset();
    }
    // Sort bounded runs so a cancelled scan never waits for a full-library sort.
    constexpr size_t runSize = 2048;
    for (size_t i = base.entries.size(); i < entries.size(); i += runSize) {
        if (cancelled) {
            return;
        }
        std::sort(entries.begin() + i, entries.begin() + std::min(i + runSize, entries.size()), byName);
    }
    auto first = entries.begin() + base.entries.size();
    const auto added = entries.size() - base.entries.size();
    for (size_t width = runSize; width < added; width *= 2) {
        for (size_t i = 0; i + width < added; i += 2 * width) {
            if (cancelled) {
                return;
            }
            std::inplace_merge(first + i, first + i + width, first + std::min(added, i + 2 * width), byName);
        }
    }
    if (cancelled) {
        return;
    }
    std::inplace_merge(entries.begin(), first, entries.end(), byName);
    // Roll up only this page. A parent includes its own recordings and every descendant.
    std::map<String, int> totals;
    for (int i = 0; i < base.folders.size(); ++i) {
        totals.emplace(base.folders[i], base.counts[i]);
    }
    for (const auto& [folder, files] : direct) {
        if (cancelled) {
            return;
        }
        for (auto parent = folder; parent != directory && parent.isAChildOf(directory);
                parent = parent.getParentDirectory()) {
            totals[parent.getRelativePathFrom(directory)] += files;
        }
    }
    for (const auto& [path, files] : totals) {
        data->folders.add(path);
    }
    data->folders.sortNatural();
    data->counts.reserve(totals.size());
    for (const auto& path : data->folders) {
        data->counts.push_back(totals.at(path));
    }
    complete = true;
}

int SampleLibrary::found() const {
    return pending ? pending->count.load() : (int) index->entries.size();
}

bool SampleLibrary::publish() {
    if (!pending || !pending->complete) {
        return false;
    }
    cursor = std::move(pending->next);
    scanner.addJob([old = std::move(index)] {});
    index = std::move(pending->data);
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
    const int end = jmin(size(), first + count);
    for (int i = jmax(0, first); i < end; ++i) {
        const auto& file = at(i).file;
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

int SampleLibrary::Index::scopeFor(const File& file) const {
    const auto matches = std::equal_range(entries.begin(), entries.end(), entryFor(file, {}), byName);
    for (auto it = matches.first; it != matches.second; ++it) {
        if (it->file == file) {
            return it->folder.isEmpty() ? 0 : 3 + folders.indexOf(it->folder);
        }
    }
    // In project includes missing files and recordings outside the published pages.
    return 2;
}

void SampleLibrary::filter(int scope, const String& text, const File& selection) {
    query = std::make_shared<Results>();
    std::set<File> files;
    if (scope == 1 || scope == 2 || scope == containingFolder) {
        files = scope == 1 ? stars : projectFiles;
    }
    worker.addJob([base = index, scope, text, selection, files = std::move(files),
            ticket = std::weak_ptr<Results>(query)] {
        if (ticket.expired()) {
            return;
        }
        const int resolved = scope == containingFolder ? base->scopeFor(selection) : scope;
        const auto path = resolved >= 3 ? base->folders[resolved - 3] : String();
        auto data = base;
        if (resolved == 1 || resolved == 2) {
            data = std::make_shared<Index>();
            for (const auto& file : files) {
                data->entries.push_back(entryFor(file, file.getParentDirectory().getFileName()));
            }
            std::sort(data->entries.begin(), data->entries.end(), byName);
        }
        const auto words = StringArray::fromTokens(text.toLowerCase(), true);
        const auto prefix = path + File::getSeparatorString();
        const bool all = path.isEmpty() && words.isEmpty();
        int selected = -1;
        std::vector<int> rows;
        if (!all || selection != File()) {
            for (int i = 0; i < (int) data->entries.size(); ++i) {
                if (ticket.expired()) {
                    return;
                }
                const auto& item = data->entries[i];
                if (!all) {
                    if (path.isNotEmpty() && item.folder != path && !item.folder.startsWith(prefix)) {
                        continue;
                    }
                    if (!std::all_of(words.begin(), words.end(), [&](const String& word) { return item.search.contains(word); })) {
                        continue;
                    }
                    rows.push_back(i);
                }
                if (item.file == selection) {
                    selected = all ? i : (int) rows.size() - 1;
                    if (all) {
                        break;
                    }
                }
            }
        }
        if (auto target = ticket.lock()) {
            target->scope = resolved;
            target->data = data;
            target->rows = std::move(rows);
            target->all = all;
            target->selected = selected;
            target->complete = true;
        }
    });
}

bool SampleLibrary::publishFilter() {
    if (!query || !query->complete) {
        return false;
    }
    if (results && results->data != query->data) {
        worker.addJob([old = std::move(results)] {});
    }
    results = std::move(query);
    return true;
}

int SampleLibrary::size() const {
    return results ? (int) (results->all ? results->data->entries.size() : results->rows.size()) : 0;
}

const SampleLibrary::Entry& SampleLibrary::at(int row) const {
    return results->data->entries[results->all ? row : results->rows[row]];
}

}
