#!/usr/bin/env python3
"""Check/apply/revert the exact JUCE 8.0.4 audio channel-core patch."""
from juce_sdk_patch import run


if __name__ == '__main__':
    run('patches/juce/8.0.4/audio-device-channel-selection-core.json', __doc__)
