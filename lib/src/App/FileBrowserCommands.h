#pragma once

#include "JuceHeader.h"

namespace FileBrowserCommands {

struct NewFolder {
    enum class Status { Created, EmptyName, Failed };
    Status status { Status::Failed };
    juce::File folder;
};

// Original Cycle FileChooserDialog operation; toolkit hosts own the prompt,
// error presentation and directory-view refresh.
NewFolder createFolder(const juce::File& parent, const juce::String& rawName);

}
