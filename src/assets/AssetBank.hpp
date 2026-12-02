#pragma once

#include "../compiler/CompiledBank.hpp"
#include "../core/Diagnostics.hpp"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace decl_audio::assets
{
    inline constexpr std::uint32_t kRequiredSampleRate = 48000; // todo

    struct DecodedBuffer final
    {
        std::vector<float> samples;
        std::uint64_t frame_count = 0;
        std::uint32_t channel_count = 0;
        std::uint32_t sample_rate = 0;

        [[nodiscard]] std::size_t SampleCount() const noexcept
        {
            return samples.size();
        }
    };

    // An asset as stored in a built .dacbank: codec tag, format metadata and the encoded payload.
    // Produced by tools (AssetEncoder), consumed by the bank loader via DecodeEncodedAsset.
    struct EncodedAsset final
    {
        compiler::AssetCodec codec = compiler::AssetCodec::PcmF32;
        std::uint64_t frame_count = 0;
        std::uint32_t channel_count = 0;
        std::uint32_t sample_rate = 0;
        std::vector<std::uint8_t> bytes;
    };

    struct AssetBank final
    {
        std::vector<DecodedBuffer> buffers;
        std::vector<std::filesystem::path> source_paths;

        [[nodiscard]] const DecodedBuffer &GetBuffer(compiler::AssetId id) const
        {
            return buffers.at(static_cast<std::size_t>(id));
        }

        [[nodiscard]] const std::filesystem::path &GetSourcePath(compiler::AssetId id) const
        {
            return source_paths.at(static_cast<std::size_t>(id));
        }
    };

    struct LoadResult final
    {
        AssetBank bank;
        std::vector<decl_audio::Diagnostic> diagnostics;

        [[nodiscard]] bool HasErrors() const noexcept
        {
            return decl_audio::HasErrors(diagnostics);
        }
    };

    [[nodiscard]] LoadResult LoadAssetBank(const compiler::CompiledBank &compiled_bank, const std::filesystem::path &source_path);
    // Decodes an encoded asset into float PCM. The decoded format must match the stored metadata exactly
    // (channels, sample rate, frame count); any mismatch is an error. Returns false and sets out_error on failure.
    [[nodiscard]] bool DecodeEncodedAsset(const EncodedAsset &asset, DecodedBuffer &out_buffer, std::string &out_error);

    [[nodiscard]] std::string DumpAssetBank(const compiler::CompiledBank &compiled_bank, const AssetBank &asset_bank);
} // namespace decl_audio::assets
