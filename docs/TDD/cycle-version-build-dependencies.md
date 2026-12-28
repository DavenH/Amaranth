# Cycle custom standalone revision dependencies

Status: verified for the custom-standalone C++ common-config boundary.

## Authority and boundary

Cycle's CMake version values remain authoritative. The Git-count revision changes
on configure. Previously the common JUCE app configuration included the full
generated CycleVersion.h, invalidating ordinary runtime and test SDK objects
after a commit even when their source and compiler flags stayed unchanged.

Generate CycleVersionCode.h from the existing numeric code, and include it from
the full generated header. Common configuration uses that stable header for
custom standalone C++ configuration. Plugin, default standalone and enabled ARA configurations
retain the full header. No SDK/generated JUCE wrapper body changes.

Actual reporting consumers keep explicit full-version includes. ApplicationStartup
receives its full ProjectInfo::versionString through cycle/CycleDefs.h; About
includes the full header directly. Both preserve the existing full revision.
Code remains 0x10900 from one CMake definition. There is no new version fallback,
alternate release scheme or serialization change.

## Scope and evidence

Source preprocessing preserves the plugin/default-standalone/ARA macro values and
full reporting expansion. Debug CycleQt, original test host and native model host
build with the new boundary. The first common-header change incurs its normal
rebuild. See build/axe-marker-build-efficiency-review/ and
build/axe-envelope-fixes-build/receipt.json.

Explicit CycleDefs consumers retain revision dependencies. The recorded initial
census found two of twenty SynthRuntime units and twenty-three of 270 original
test units in that category. The intended saving is the removed common-config
fanout; it does not eliminate every revision-dependent compilation. The C
Sheenbidi helper lacks the custom-standalone flag and keeps its default-config
full-header dependency. It remains recorded as a qualified volatile consumer.

After one real coherent commit, regenerate and rebuild the same targets once.
Require unchanged stable-code bytes/mtime, the actual full-revision delta,
unchanged C++ SDK/ordinary-runtime objects and updated About/ApplicationStartup
objects. Keep source/cache/flags/compile commands fixed. The read-only recorder
and recipe are in build/axe-marker-build-efficiency-review/postcommit-proof*.
No application launch or broad interaction suite is needed for that proof.

The real postcommit proof passes for revision 4870→4871. Stable-code bytes and
mtime remain unchanged. All sixteen monitored C++ SDK and eighteen ordinary
runtime objects stay unchanged; About, ApplicationStartup, two explicit voice
consumers and the default-config C helper rebuild as expected. The same three
targets configure/build successfully with stable source/SDK inputs (117.15s
build). This is an observed narrow rebuild, not a matched overall speedup ratio.
Snapshots and the comparison are in build/axe-marker-build-efficiency-review/;
the build receipt is build/axe-version-revision-only-proof/receipt.json.

Production scope is four small CMake/template/configuration edits. CMake owns
version generation; the common configuration owns admission of version headers;
reporting consumers own their explicit full-version dependency. Plugin binary
validation is outside this custom-standalone dependency change; its existing
header admission and version macro expansions are preserved.
