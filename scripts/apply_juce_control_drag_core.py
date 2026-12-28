#!/usr/bin/env python3
"""Check/apply/revert the exact JUCE 8.0.4 control drag-core patch."""
from juce_sdk_patch import run


if __name__ == '__main__':
    run('patches/juce/8.0.4/control-drag-core.json', __doc__)
