# Amaranth State Provider 1.0

## Discover a provider

Include [IStateProvider.h](IStateProvider.h) with the VST3 SDK on the include path.
Query the **processor component** using `Amaranth::IStateProvider_iid`. The four
VST3 UID words are `D7F3D8F3 37904CAD A02A746E AFF24E82`. Use the SDK's UID
encoding for the platform. A successful query returns one owned reference.
Release it before unloading the component. Providers implement the usual
`FUnknown` identity, query and reference counting rules.

```cpp
void* result = nullptr;
if (component->queryInterface(Amaranth::IStateProvider_iid, &result) == Steinberg::kResultOk) {
    auto* provider = static_cast<Amaranth::IStateProvider*>(result);
    constexpr char query[] = R"({"api":1,"method":"capabilities"})";
    // receive has IStateProvider::Reply's calling convention and signature.
    const auto status = provider->request(query, sizeof(query) - 1, context, receive);
    provider->release();
    // Only consume the copied reply if status == Steinberg::kResultOk.
}
```

In JUCE the processor returns a `VST3ClientExtensions` object and handles
`queryIAudioProcessor`. The host uses `AudioPluginInstance::getExtensions`,
`visitVST3Client` and `getIComponentPtr()`. No editor or audio preparation is required.

## Transport and compatibility

* Make calls serially on the component's main thread, outside audio processing.
  Never re-enter the provider in a callback. Exceptions must stay inside the caller.
* Each message is one UTF-8 JSON object, up to 64 MiB, sized in bytes, without
  a trailing NUL. Use unique keys, finite numbers and a maximum nesting depth of 128.
* Input, callback and context are borrowed until `request` returns. On
  `kResultOk` the reply runs exactly once on the calling thread before return.
  Its buffer is borrowed only during the callback. Copy any bytes you need.
  Other transport results mean no reply. Use `kInvalidArgument` for invalid
  pointers or input size and `kInternalError` for an internal transport failure.
* Requests include integer `api: 1` and a case-sensitive `method`. Replies contain
  `api: 1` and boolean `ok`. Ignore unknown envelope fields. On failure return
  `{"api":1,"ok":false,"error":{"code":"invalidState","message":"…"}}`.
  Codes include `invalidRequest`, `unsupportedApi`, `unsupportedMethod`,
  `unavailable`, `incompatibleState`, `invalidState`, `invalidSelection` and `tooLarge`.
  Unknown errors are failures. Never apply partial output.
* Implement `capabilities` and `describeState`. Advertise other methods individually.
  Composition requires comparison and validation. Example discovery reply for
  a third-party instrument follows.

```json
{"api":1,"ok":true,"minor":0,"provider":"org.example.synth","schema":1,
 "methods":["describeState","compareStates","composeState","validateState"],
 "sources":["current","lastCapture"]}
```

Choose a stable, globally unique provider string and a positive integer schema.
A **state** is an object with those same `provider` and `schema` fields and a
provider-defined JSON object `data`. Preserve the whole object. Reject incompatible
inputs. Keep the normal plug-in state for recall even if no provider is installed.

## Methods

All four operations are read-only with respect to the live instance and host.
An example exchange uses a fictional instrument whose only field is gain.

### describeState

`source` defaults to `current`. Providers must support this source. Optional
`lastCapture` returns the exact snapshot used in the most recent ordinary processor
state save, or `unavailable` if there has been none. Query immediately after
a successful save in the same serialized operation. The host binds the returned
report to its slot, plug-in identity, provider, schema and digest of the **exact
saved bytes**. Discard stale bindings. A fresh live read alone cannot prove a
match with a prior save.

```json
{"api":1,"method":"describeState","source":"current"}
{"api":1,"ok":true,"state":{"provider":"org.example.synth","schema":1,"data":{"gain":0.5}}}
```

### compareStates

Compare two detached states, from `before` to `after`. Return an ordered
`changes` array, empty for equal states. Each change has a nonempty, unique
string `id`, provider-defined string `kind`, human-readable `label` and
`operation` of `add`, `remove` or `replace`. Optional `before` and `after` are
display values. Omit large payloads. IDs are opaque, deterministic for the same
pair and valid only for that pair. Hosts must discard selections when either
endpoint changes. Labels and array offsets are unsuitable identities.

```json
{"api":1,"method":"compareStates","before":{"provider":"org.example.synth","schema":1,"data":{"gain":0.5}},"after":{"provider":"org.example.synth","schema":1,"data":{"gain":0.8}}}
{"api":1,"ok":true,"changes":[{"id":"gain","kind":"parameter","label":"Gain","operation":"replace","before":0.5,"after":0.8}]}
```

### composeState

Pass the same endpoints and an array `take` of change IDs. Start with `before`
and take only those changes from `after`. Empty selects nothing. Selecting all
must reproduce the semantics of `after`. Reject unknown or duplicate IDs and
invalid combinations. Validate dependencies before returning a new detached
state. No implicit changes to other fields, state loading, undo or publication.

```json
{"api":1,"method":"composeState","before":{"provider":"org.example.synth","schema":1,"data":{"gain":0.5}},"after":{"provider":"org.example.synth","schema":1,"data":{"gain":0.8}},"take":["gain"]}
{"api":1,"ok":true,"state":{"provider":"org.example.synth","schema":1,"data":{"gain":0.8}}}
```

### validateState

Check the detached state against schema and domain constraints, including
dependencies. Return `ok:false` with an error on failure.

```json
{"api":1,"method":"validateState","state":{"provider":"org.example.synth","schema":1,"data":{"gain":0.8}}}
{"api":1,"ok":true,"valid":true}
```

Version 1 has no command that installs a composed state. A semantic state is
independent of VST3's host-specific binary container.
