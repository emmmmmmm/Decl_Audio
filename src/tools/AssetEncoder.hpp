#pragma once

// Bank-build-time asset encoding. Tool-only: linked into the Validator and tests, never into the
// runtime engine, so the runtime does not depend on libvorbis/libogg (it decodes with stb_vorbis).

#include "../assets/AssetBank.hpp"
#include "../compiler/CompilerTypes.hpp"
#include "../core/Diagnostics.hpp"

#include <string>
#include <vector>

namespace decl_audio::tools
{
    // Encodes one decoded buffer with the requested codec. Returns false and sets out_error on failure.
    [[nodiscard]] bool EncodeAsset(const assets::DecodedBuffer &buffer,
                                   const compiler::AssetEncoding &encoding,
                                   assets::EncodedAsset &out_asset,
                                   std::string &out_error);

    // Encodes every buffer in the bank (index-aligned with AssetId). Appends one Error diagnostic per failed asset.
    [[nodiscard]] std::vector<assets::EncodedAsset> EncodeAssetBank(const compiler::CompiledBank &compiled_bank,
                                                                    const assets::AssetBank &asset_bank,
                                                                    std::vector<Diagnostic> &out_diagnostics);
} // namespace decl_audio::tools
