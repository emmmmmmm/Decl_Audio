# Decl_Audio

Decl is a tag-driven audio engine intended to keep sound behavior out of gameplay code. Game code publishes tags, values, and events; the audio engine reacts to that state declaratively.

```
SetTag(engine, "player",  "surface.grounded");
SetTag(engine, "player",  "movement.walking");
SetValue(engine, "player", "speed", 4.2f);
Update(engine);
// -> footstep behavior matched, instance spawned, audio thread plays it
```

---

## How it works

Behaviors live in JSON. They  define behavior reactively; each behavior says: *when these tags are present and these conditions hold, run this program.* The engine matches world state against those behaviors and manages instance lifetimes automatically. 

```json
{
  "behaviors": [
    {
      "id": "movement.footsteps",
      "matchTags": ["surface.grounded", "movement.walking"],
      "parameters": ["speed"],
      "matchConditions": [{ "parameter": "speed", "op": ">=", "value": 0.1 }],
      "program": [
        { "type": "random", "assets": ["audio/step_a.wav", "audio/step_b.wav"], "volume": 0.9 }
      ]
    }
  ]
}
```

A match starts the behavior. The match going away sends a stop - the current pass finishes cleanly before the instance retires.

---

## Authoring

### Container types

| Type       | Description                                                                       |
| ---------- | --------------------------------------------------------------------------------- |
| `oneshot`  | Play once and advance                                                             |
| `loop`     | Repeat (`loopCount: -1` = infinite)                                               |
| `random`   | Pick one asset from `assets` on each entry                                        |
| `sequence` | Play children in order (compiler flattens to linear)                              |
| `select`   | Choose one child on entry, run it for the match lifetime                          |
| `blend`    | Run both children simultaneously, mix by `parameter` (0 -> child A, 1 -> child B) |

### Match conditions

Conditions are ANDed. Supported operators: `<`, `<=`, `==`, `>=`, `>`, `!=`.

```json
"matchConditions": [
  { "parameter": "health", "op": "<", "value": 0.25 }
]
```

Parameters used in conditions must be declared in `"parameters"`.

### Tag namespaces and specificity

The first component of a tag (everything before the first `.`) is its **namespace**. Each namespace is exclusive: setting a tag automatically evicts any other tag that shares the same first component on that entity.

```
SetTag(engine, "player", "movement.grounded");
SetTag(engine, "player", "movement.walking");  // evicts movement.grounded
// entity now has: movement.walking
```

This means tags from different namespaces coexist freely, while tags within the same namespace are mutually exclusive states. Bare tags (no `.`) each form their own singleton namespace.

When multiple behaviors match an entity, the engine picks the **most specific** one per competing group. Specificity is scored as `(matchTag count × 100) + sum of tag dot-depths`. A behavior that requires more tags always beats a more general one; non-competing behaviors (neither is a subset of the other) both fire simultaneously.

```json
{ "id": "footstep_default", "matchTags": ["step"] }
{ "id": "footstep_walking", "matchTags": ["step", "movement.walking"] }
// entity has [step, movement.walking] -> footstep_walking wins (score 201 vs 100)
```

### Transient tags

Tags submitted via `SetTransientTag` are active for exactly one `Update()` pass, then cleared automatically. Use these for events like footsteps or weapon fires.

### Spatialization

Add a `"spatialization"` block to a behavior for panned, distance-attenuated playback. Listener position is set separately.

```json
"spatialization": {
  "minDistance": 1.0,
  "maxDistance": 20.0,
  "attenuation": "linear"
}
```

Set source position via `SetPosition(engine, entityId, x, y, z)` and listener via `SetListenerPosition(engine, x, y, z)`.

### Asset encoding

Source assets can be WAV, FLAC, MP3 or Ogg Vorbis (48 kHz, mono or stereo). When a bank is built into a `.dacbank` (see [CLI](#cli)), its audio is stored uncompressed by default. To store it as Ogg Vorbis instead, add `assetEncoding` to the bank's root object:

```json
{
  "assetEncoding": { "codec": "vorbis", "quality": 0.5 },
  "behaviors": [ ... ]
}
```

| Field     | Values                                   | Default |
|-----------|------------------------------------------|---------|
| `codec`   | `"pcm"` (uncompressed float), `"vorbis"` | `"pcm"` |
| `quality` | `-0.1` .. `1.0` (Vorbis VBR quality)     | `0.5`   |

Quality guide (approximate bitrates for 48 kHz stereo):

| `quality` | ~Bitrate   | Good for                                                         |
|-----------|------------|------------------------------------------------------------------|
| `0.3`     | ~112 kbps  | Ambience, dialogue, sounds that play quietly or under other audio |
| `0.5`     | ~160 kbps  | Default. Most sound effects; hard to tell apart from the source   |
| `0.7`     | ~224 kbps  | Music, and transient-heavy sounds such as impacts and cymbals     |

Vorbis banks are typically 10–15x smaller than uncompressed ones. The setting applies to every asset in the bank, and the engine decodes all assets into memory when the bank loads, so it has no effect on playback cost.

### Blend example

```json
{
  "id": "engine.rumble",
  "matchTags": ["vehicle.engine_on"],
  "parameters": ["rpm"],
  "program": [
    {
      "type": "blend",
      "parameter": "rpm",
      "children": [
        { "type": "loop", "asset": "audio/engine_idle.wav", "loopCount": -1, "volume": 1.0 },
        { "type": "loop", "asset": "audio/engine_high.wav", "loopCount": -1, "volume": 1.0 }
      ]
    }
  ]
}
```

`rpm = 0` -> idle only. `rpm = 1` -> high only. Values in between mix both.

---

## C API

```c
// Engine lifecycle
EngineConfig cfg = GetDefaultConfig();
DeclAudioEngine* engine = nullptr;
CreateEngine(&cfg, &engine);
LoadBehaviors(engine, "path/to/behaviors.json");

// Per-frame
SetTag(engine, "player", "movement.walking");
SetValue(engine, "player", "speed", 4.2f);
SetPosition(engine, "player", x, y, z);
Update(engine);   // drains commands, runs resolver, sends audio commands

// Cleanup
DestroyEntity(engine, "player");
DestroyEngine(engine);
```

The engine ships as a compiled shared library (DLL/.so) with this C header as the sole public contract.

### EngineConfig

| Field                  | Description                                                          |
| ---------------------- | -------------------------------------------------------------------- |
| `sample_rate`          | Device sample rate (default: 48000)                                  |
| `output_channel_count` | Output channels (default: 2)                                         |
| `callback_frame_count` | Frames per audio callback block                                      |
| `max_instances`        | Hard voice ceiling - exceeding it terminates loudly                  |
| `backend`              | `DECL_AUDIO_BACKEND_PLATFORM_DEFAULT` or `DECL_AUDIO_BACKEND_SILENT` |

---

## Build

**Visual Studio 2022** - open `Decl_Audio.sln`, target `x64 Debug` or `x64 Release`.

Output: `x64/Debug/Decl_Audio/Decl_Audio.dll`

**CMake (Linux / cross-platform, CMake ≥ 3.21):**
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
./build/decl_audio_tests
```

## CLI

Decl_Audio.SandboxCLI is a small interactive test app:

Supported commands in the prompt:
```bash
help
tag <entity> <tag>
clear <entity> <tag>
transient <entity> <tag>
float <entity> <key> <value>
pos <entity> <x> <y> <z>
listener <x> <y> <z>
destroy <entity>
dump
exit
```

### Validator

`Decl_Audio.Validator` checks an authoring file and builds it into a binary `.dacbank`:

```bash
Decl_Audio.Validator validate <behavior-bank.json>
Decl_Audio.Validator build    <behavior-bank.json> <output.dacbank>
```

`build` applies the bank's [`assetEncoding`](#asset-encoding) and prints the size of the audio data before and after encoding.

## Third-party code

| Library                                                  | Used for                                    | License                 |
|----------------------------------------------------------|---------------------------------------------|-------------------------|
| [miniaudio](https://github.com/mackron/miniaudio)        | Audio device I/O, WAV/FLAC/MP3 decoding     | Public domain / MIT-0   |
| [stb_vorbis](https://github.com/nothings/stb)            | Ogg Vorbis decoding (runtime)               | Public domain / MIT     |
| [libogg, libvorbis](https://xiph.org/)                   | Ogg Vorbis encoding (Validator only)        | BSD-3-Clause            |
| [nlohmann/json](https://github.com/nlohmann/json)        | Authoring JSON parsing                      | MIT                     |
| [Quaternion](https://github.com/FrankAstier/quaternion) | Rotation math                               | MIT                     |

Third-party code keeps its own license; see the license notice in each library's files under `src/ThirdParty/`.

## License

Decl_Audio is dual-licensed under either of

- [MIT license](LICENSE-MIT)
- [Apache License, Version 2.0](LICENSE-APACHE)

at your option.

Unless you explicitly state otherwise, any contribution intentionally submitted for inclusion in this project by you, as defined in the Apache-2.0 license, shall be dual-licensed as above, without any additional terms or conditions.
