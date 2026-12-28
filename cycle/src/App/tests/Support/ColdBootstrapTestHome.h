#pragma once

#include <cstdlib>

#include <catch2/catch_test_macros.hpp>

#include "JuceHeader.h"

namespace ColdBootstrapProof {
    // Cold production Settings opens its real preferences. Tests isolate that I/O
    // rather than replacing Settings initialization or altering production paths.
    class PrivateHome final {
    public:
        PrivateHome() :
                previousHome   (std::getenv("HOME"))
            ,   previousConfig (std::getenv("XDG_CONFIG_HOME"))
            ,   hadHome        (std::getenv("HOME") != nullptr)
            ,   hadConfig      (std::getenv("XDG_CONFIG_HOME") != nullptr)
            ,   directory      (juce::File::getSpecialLocation(juce::File::tempDirectory)
                                        .getNonexistentChildFile("cycle-cold-bootstrap", {}, false)) {
            REQUIRE(directory.createDirectory().wasOk());
            REQUIRE(directory.getChildFile("config").createDirectory().wasOk());
            set("HOME", directory.getFullPathName(), true);
            set("XDG_CONFIG_HOME", directory.getChildFile("config").getFullPathName(), true);
        }

        ~PrivateHome() {
            set("HOME", previousHome, hadHome);
            set("XDG_CONFIG_HOME", previousConfig, hadConfig);
            directory.deleteRecursively();
        }

    private:
        static void set(const char* key, const juce::String& value, bool present) {
          #if JUCE_WINDOWS
            _putenv_s(key, present ? value.toRawUTF8() : "");
          #else
            if (present) {
                setenv(key, value.toRawUTF8(), 1);
            } else {
                unsetenv(key);
            }
          #endif
        }

        juce::String previousHome;
        juce::String previousConfig;
        bool hadHome;
        bool hadConfig;
        juce::File directory;
    };
}
