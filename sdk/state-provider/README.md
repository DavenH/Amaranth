# Amaranth State Provider

An optional interface for comparing and composing instrument and effect states.
A plug-in owns the meaning of its state. A host can present changes and request
a validated selection without decoding proprietary data.

| Version | Specification | VST3 declaration |
| --- | --- | --- |
| 1.0 | [Message contract and examples](v1/README.md) | [IStateProvider.h](v1/IStateProvider.h) |

Host and plug-in authors can implement the protocol independently. The VST3
binding needs the VST3 SDK headers. It has no JUCE or Amaranth runtime dependency.
The JSON messages are independent of the transport. A host with an isolation
process can forward them to the process that owns the component.

Version each transport ABI, the message protocol and each provider's snapshot
schema independently. Incompatible ABI or protocol changes get a new interface
ID and version directory. Additive capabilities use a minor revision. Keep old
versions discoverable for hosts that still use them.

## Reference implementations

* [Cycle 2](../../cycle-v2/Plugin/StateProvider.cpp) implements processor discovery,
  dispatch and lifetime management. Its [patch operations](../../cycle-v2/Plugin/PatchDiff.cpp)
  illustrate provider-defined selection units.
* [The JUCE host test](../../daw/tests/TestCycleAutomation.cpp) loads the built
  VST3 and uses the public header to exercise all methods. See the
  [build and verification instructions](../../cycle-v2/README.md#state-comparison-for-hosts).
