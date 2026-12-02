#include "pch.h"

// stb_vorbis declarations must be visible before the miniaudio implementation so that
// miniaudio enables its built-in Vorbis decoding backend (MA_HAS_VORBIS).
#define STB_VORBIS_HEADER_ONLY
#include "../ThirdParty/Vorbis/stb_vorbis.c"

#define MINIAUDIO_IMPLEMENTATION
#include "Miniaudio.hpp"

// stb_vorbis implementation.
#undef STB_VORBIS_HEADER_ONLY
#include "../ThirdParty/Vorbis/stb_vorbis.c"
