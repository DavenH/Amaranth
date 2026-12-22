#include "DocumentLibrary.h"
#include "AppConstants.h"
#include "SingletonRepo.h"
#include "Doc/Document.h"
#include "../Definitions.h"
#include "../Util/Util.h"

DocumentLibrary::DocumentLibrary(SingletonRepo* repo) :
        SingletonAccessor   (repo, "DocumentLibrary")
    ,   shouldOpenDefault   (formatSplit(false, true)) {
}

void DocumentLibrary::handleAsyncUpdate() {
    load(pendingPresetIndex.exchange(NullPresetIndex));
}

void DocumentLibrary::init() {
    readDocuments(getStrConstant(DocumentsDir));
}

void DocumentLibrary::readDocuments(const String& dir) {
    allDocs.clear();

    if (dir.isEmpty()) {
        return;
    }

    File directory(dir);

    if (!directory.exists() || !directory.isDirectory()) {
        return;
    }

    Array<File> files;
    directory.findChildFiles(files, File::findFiles, false, "*." + getStrConstant(DocumentExt),
                             File::FollowSymlinks::no);

    files.sort();
    for (auto& file : files) {
        DocumentDetails details;

        int64 millis = file.getCreationTime().toMilliseconds();

        details.setDateMillis   (millis);
        details.setFilename     (file.getFullPathName());
        details.setName         (file.getFileNameWithoutExtension());
        details.setRevision     (-1);
        details.setSizeBytes    ((int) file.getSize());

        std::unique_ptr<InputStream> stream(file.createInputStream());

        if (Document::readHeader(stream.get(), details, getConstant(DocMagicCode))) {
            int code = details.getKey().hashCode();

            if (dismissedSet.find(code) != dismissedSet.end()) {
                continue;
            }

            if(ratingsMap.contains(code)) {
                details.setRating(ratingsMap[code]);
            }

            allDocs.add(details);
        }
    }
}

void DocumentLibrary::bindPrograms(const File& initial, std::function<void(const File&)> open) {
    openProgram = std::move(open);
    if (initial.existsAsFile()) {
        readDocuments(initial.getParentDirectory().getFullPathName());
    }
    for (int index = 0; index < allDocs.size(); ++index) {
        if (allDocs.getReference(index).getFilename() == initial.getFullPathName()) {
            currentPresetIndex = index;
            break;
        }
    }
}

String DocumentLibrary::syncProgram(const DocumentDetails& details) {
    // A restored document already contains the edited sound. Only reconcile
    // the host's program identity, without opening the factory file again.
    pendingPresetIndex = NullPresetIndex;
    const auto key = details.getKey();
    for (int index = 0; index < allDocs.size(); ++index) {
        const auto& candidate = allDocs.getReference(index);
        if (candidate.getKey() == key) {
            currentPresetIndex = index;
            return candidate.getFilename();
        }
    }
    return {};
}

void DocumentLibrary::load(int index) {
    if (isPositiveAndBelow(index, allDocs.size())) {
        currentPresetIndex = index;
        DocumentDetails doc = allDocs[index];
        File file(doc.getFilename());

        if (openProgram) {
            openProgram(file);
        } else {
            getObj(Document).open(file.getFullPathName());
        }
    }
}

void DocumentLibrary::triggerAsyncLoad(int index) {
    pendingPresetIndex = index;
    triggerAsyncUpdate();
}

String DocumentLibrary::getProgramName(int index) {
    if (isPositiveAndBelow(index, allDocs.size())) {
        return allDocs.getReference(index).getName();
    }

    return {};
}

bool DocumentLibrary::readSettingsFile() {
    String filename(getStrConstant(DocSettingsDir));

    if (filename.isEmpty()) {
        settingsArePending = true;
        return false;
    }

    File file(filename);
    XmlDocument settingsDoc(file);
    std::unique_ptr<XmlElement> elem = settingsDoc.getDocumentElement(false);

    if (elem == nullptr || !file.existsAsFile()) {
        for (auto &allDoc : allDocs) {
            int code = allDoc.getKey().hashCode();

            if(allDoc.getRating() > 0.f) {
                ratingsMap.set(code, allDoc.getRating());
            }
        }

        settingsArePending = true;
    } else {
        if (XmlElement* ratingsElem = elem->getChildByName("Ratings")) {
            for(auto ratingElem : ratingsElem->getChildWithTagNameIterator("Rating")) {
                int code    = ratingElem->getIntAttribute("code", 0);
                float value = ratingElem->getDoubleAttribute("value", 0);

                if(code != 0) {
                    ratingsMap.set(code, value);
                }
            }
        }

        if (XmlElement* dismissed = elem->getChildByName("Dismissed")) {
            for(auto dissedElem : dismissed->getChildWithTagNameIterator("Dismissal")) {
                int code = dissedElem->getIntAttribute("code", 0);

                if(code != 0) {
                    dismissedSet.insert(code);
                }
            }
        }

        if (XmlElement* downloaded = elem->getChildByName("DownloadedPresets")) {
            for(auto dldElem : downloaded->getChildWithTagNameIterator("Download")) {
                int code = dldElem->getIntAttribute("code", 0);

                if(code != 0) {
                    downloadedSet.insert(code);
                }
            }
        }
    }

    return true;
}

void DocumentLibrary::writeSettingsFile() {
    if (Util::assignAndWereDifferent(settingsArePending, false)) {
        std::unique_ptr<XmlElement> docElem(new XmlElement("PresetSettings"));

        {
            auto* ratingsElem = new XmlElement("Ratings");
            HashMap<int, float>::Iterator iter(ratingsMap);

            while (iter.next()) {
                auto* rating = new XmlElement("Rating");

                rating->setAttribute("code",  iter.getKey());
                rating->setAttribute("value", iter.getValue());
                ratingsElem->addChildElement(rating);
            }

            docElem->addChildElement(ratingsElem);
        }

        {
            auto* dismissed = new XmlElement("Dismissed");

            for (int it : dismissedSet) {
                auto* dissed = new XmlElement("Dismissal");

                dissed->setAttribute("code", it);
                dismissed->addChildElement(dissed);
            }

            docElem->addChildElement(dismissed);
        }

        {
            auto* downloaded = new XmlElement("DownloadedPresets");

            for (int it : downloadedSet) {
                auto* dldElem = new XmlElement("Download");

                dldElem->setAttribute("code", it);
                downloaded->addChildElement(dldElem);
            }

            docElem->addChildElement(downloaded);
        }

        String docString = docElem->toString();
        String filename(getStrConstant(DocSettingsDir));

        if (filename.isEmpty()) {
            jassertfalse;
            return;
        }

        File file(filename);
        File parent = file.getParentDirectory();

        if (!parent.exists()) {
            if (!parent.createDirectory().wasOk()) {
                settingsArePending = true;
                return;
            }
        }

        if(file.existsAsFile()) {
            (void) file.deleteFile();
        }

        if(! file.create().wasOk()) {
            return;
        }

        std::unique_ptr<FileOutputStream> fileStream = file.createOutputStream();

        if (fileStream != nullptr) {
            fileStream->writeString(docString);
            fileStream->flush();
        }
    }
}
