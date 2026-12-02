#pragma once

#include "../assets/AssetBank.hpp"
#include "../compiler/CompiledBank.hpp"
#include "Diagnostics.hpp"

#include <cstdint>
#include <vector>

namespace decl_audio::serialization
{
    inline constexpr std::uint32_t kBankMagic   = 0xDEC1A0D1u;
    // v2: each asset is stored as { codec, frame_count, channels, sample_rate, byte_count, bytes } (see AssetCodec).
    inline constexpr std::uint32_t kBankVersion = 2u;

    struct LoadBankResult final
    {
        compiler::CompiledBank compiled_bank;
        assets::AssetBank      asset_bank;
        std::vector<Diagnostic> diagnostics;

        [[nodiscard]] bool HasErrors() const noexcept
        {
            return decl_audio::HasErrors(diagnostics);
        }
    };

    // Deserialize a .dacbank binary file into a CompiledBank + AssetBank.
    // Encoded assets are decoded to float PCM during the load.
    // Returns a result with at least one Error diagnostic on any failure.
    [[nodiscard]] LoadBankResult LoadBankFromFile(const char *bank_path);

    // Serialize a compiled bank and its already-encoded audio (index-aligned with AssetId) to a .dacbank file.
    // Encoding is done by tools (tools::EncodeAssetBank) so the runtime never links an encoder.
    // Returns false and appends an Error diagnostic on failure.
    [[nodiscard]] bool WriteBankToFile(
        const char *output_path,
        const compiler::CompiledBank &compiled_bank,
        const std::vector<assets::EncodedAsset> &encoded_assets,
        std::vector<Diagnostic> &out_diagnostics);

} // namespace decl_audio::serialization
