#include "FileBrowserCommands.h"

namespace FileBrowserCommands {

NewFolder createFolder(const juce::File& parent, const juce::String& rawName) {
    const auto name = juce::File::createLegalFileName(rawName);
    if (name.isEmpty()) {
        return { NewFolder::Status::EmptyName, {} };
    }
    const auto folder = parent.getChildFile(name);
    return { folder.createDirectory() ? NewFolder::Status::Created : NewFolder::Status::Failed, folder };
}

}
