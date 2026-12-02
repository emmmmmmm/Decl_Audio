# Vendored Xiph.Org libraries (libogg, libvorbis)

Used **only by bank-building tools** (Validator, tests) to encode assets to Ogg Vorbis.
The runtime engine (`Decl_Audio` DLL / `decl_audio_core`) does not link them; it decodes
with `Vorbis/stb_vorbis.c` through miniaudio.

| Library   | Version | Source                                                        | SHA-256 of release tarball |
|-----------|---------|---------------------------------------------------------------|----------------------------|
| libogg    | 1.3.5   | https://downloads.xiph.org/releases/ogg/libogg-1.3.5.tar.gz   | `0eb4b4b9420a0f51db142ba3f9c64b333f826532dc0f48c6410ae51f4799b664` |
| libvorbis | 1.3.7   | https://downloads.xiph.org/releases/vorbis/libvorbis-1.3.7.tar.gz | `0e982409a9c3fc82ee06e08205b1355e5c6aa4c36bca58146ef399621b0ce5ab` |

Both are BSD-3-Clause; see `libogg/COPYING` and `libvorbis/COPYING`. Binary distributions of
tools that link them must reproduce those notices.

Only the files needed for encoding were copied (no vorbisfile, examples, docs or build scripts).
Local changes: `libogg/include/ogg/config_types.h` is hand-written instead of generated.
