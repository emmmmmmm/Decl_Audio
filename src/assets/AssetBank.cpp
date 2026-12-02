#include "pch.h"

#include "AssetBank.hpp"
#include "../third_party/Miniaudio.hpp"

#include <cstring>
#include <sstream>

namespace decl_audio::assets
{
    namespace
    {
        [[nodiscard]] std::filesystem::path ResolveAssetPath(const std::filesystem::path &source_path, std::string_view asset_path)
        {
            return (source_path.parent_path() / std::filesystem::path(asset_path)).lexically_normal();
        }

        [[nodiscard]] std::string FormatDecoderError(ma_result result)
        {
            std::ostringstream stream;
            stream << "decoder failed with result " << static_cast<int>(result);
            return stream.str();
        }

        [[nodiscard]] ma_result InitDecoderForFile(const std::filesystem::path &asset_path, ma_decoder &decoder)
        {
            ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);

#ifdef _WIN32
            const std::wstring wide_path = asset_path.wstring();
            return ma_decoder_init_file_w(wide_path.c_str(), &config, &decoder);
#else
            const std::string narrow_path = asset_path.string();
            return ma_decoder_init_file(narrow_path.c_str(), &config, &decoder);
#endif
        }

        [[nodiscard]] ma_decoder_config MakeDecoderConfig(ma_encoding_format encoding_format)
        {
            ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
            config.encodingFormat = encoding_format;
            return config;
        }

        // Validates the decoder's output format against engine requirements and reads every frame into out_buffer.
        // Takes ownership of the decoder (always uninitialized on return).
        [[nodiscard]] bool DecodeAllFrames(ma_decoder &decoder, DecodedBuffer &out_buffer, std::string &out_error)
        {
            struct DecoderGuard
            {
                ma_decoder &decoder;
                ~DecoderGuard() { ma_decoder_uninit(&decoder); }
            } guard{decoder};

            ma_format format = ma_format_unknown;
            ma_uint32 channels = 0;
            ma_uint32 sample_rate = 0;
            const ma_result format_result = ma_decoder_get_data_format(&decoder, &format, &channels, &sample_rate, nullptr, 0);
            if (format_result != MA_SUCCESS)
            {
                out_error = "failed to query decoder format; " + FormatDecoderError(format_result);
                return false;
            }

            if (format != ma_format_f32)
            {
                out_error = "decoder did not produce float samples";
                return false;
            }

            if (channels == 0 || channels > 2)
            {
                out_error = "unsupported channel count " + std::to_string(channels) + "; MVP supports mono or stereo assets only";
                return false;
            }

            if (sample_rate != kRequiredSampleRate)
            {
                out_error = "unsupported sample rate " + std::to_string(sample_rate) + " Hz; expected " + std::to_string(kRequiredSampleRate) + " Hz";
                return false;
            }

            ma_uint64 frame_count = 0;
            const ma_result length_result = ma_decoder_get_length_in_pcm_frames(&decoder, &frame_count);
            if (length_result != MA_SUCCESS)
            {
                out_error = "failed to query decoded frame count; " + FormatDecoderError(length_result);
                return false;
            }

            DecodedBuffer decoded_buffer;
            decoded_buffer.frame_count = frame_count;
            decoded_buffer.channel_count = channels;
            decoded_buffer.sample_rate = sample_rate;
            decoded_buffer.samples.resize(static_cast<std::size_t>(frame_count * channels));

            ma_uint64 total_frames_read = 0;
            while (total_frames_read < frame_count)
            {
                ma_uint64 frames_read = 0;
                const ma_result read_result = ma_decoder_read_pcm_frames(
                    &decoder,
                    decoded_buffer.samples.data() + static_cast<std::size_t>(total_frames_read * channels),
                    frame_count - total_frames_read,
                    &frames_read);

                total_frames_read += frames_read;

                if (read_result == MA_AT_END || frames_read == 0)
                    break;

                if (read_result != MA_SUCCESS)
                {
                    out_error = "failed while decoding; " + FormatDecoderError(read_result);
                    return false;
                }
            }

            if (total_frames_read != frame_count)
            {
                out_error = "decoder stopped early; expected " + std::to_string(frame_count) + " frames, got " + std::to_string(total_frames_read);
                return false;
            }

            out_buffer = std::move(decoded_buffer);
            return true;
        }
    } // namespace

    LoadResult LoadAssetBank(const compiler::CompiledBank &compiled_bank, const std::filesystem::path &source_path)
    {
        LoadResult result;
        result.bank.buffers.reserve(compiled_bank.asset_paths.size());
        result.bank.source_paths.reserve(compiled_bank.asset_paths.size());

        for (std::size_t asset_index = 0; asset_index < compiled_bank.asset_paths.size(); ++asset_index)
        {
            const std::string &asset_name = compiled_bank.asset_paths[asset_index];
            const std::filesystem::path resolved_path = ResolveAssetPath(source_path, asset_name);
            const std::string object_path = "asset[" + std::to_string(asset_index) + "] " + asset_name;
            const std::string source_str = source_path.string();

            if (!std::filesystem::exists(resolved_path))
            {
                result.diagnostics.push_back(MakeError(source_str, object_path, "referenced asset does not exist: " + resolved_path.string()));
                continue;
            }

            ma_decoder decoder{};
            const ma_result init_result = InitDecoderForFile(resolved_path, decoder);
            if (init_result != MA_SUCCESS)
            {
                result.diagnostics.push_back(MakeError(source_str, object_path, "failed to initialize decoder for " + resolved_path.string() + "; " + FormatDecoderError(init_result)));
                continue;
            }

            DecodedBuffer decoded_buffer;
            std::string error;
            if (!DecodeAllFrames(decoder, decoded_buffer, error))
            {
                result.diagnostics.push_back(MakeError(source_str, object_path, error + " (" + resolved_path.string() + ")"));
                continue;
            }

            result.bank.buffers.push_back(std::move(decoded_buffer));
            result.bank.source_paths.push_back(resolved_path);
        }

        return result;
    }

    bool DecodeEncodedAsset(const EncodedAsset &asset, DecodedBuffer &out_buffer, std::string &out_error)
    {
        DecodedBuffer decoded;

        switch (asset.codec)
        {
        case compiler::AssetCodec::PcmF32:
        {
            const std::size_t sample_count = static_cast<std::size_t>(asset.frame_count * asset.channel_count);
            if (asset.bytes.size() != sample_count * sizeof(float))
            {
                out_error = "pcm payload size " + std::to_string(asset.bytes.size()) + " does not match " +
                            std::to_string(sample_count) + " samples";
                return false;
            }
            decoded.frame_count = asset.frame_count;
            decoded.channel_count = asset.channel_count;
            decoded.sample_rate = asset.sample_rate;
            decoded.samples.resize(sample_count);
            if (sample_count > 0)
                std::memcpy(decoded.samples.data(), asset.bytes.data(), asset.bytes.size());
            break;
        }

        case compiler::AssetCodec::Vorbis:
        {
            const ma_decoder_config config = MakeDecoderConfig(ma_encoding_format_vorbis);
            ma_decoder decoder{};
            const ma_result init_result = ma_decoder_init_memory(asset.bytes.data(), asset.bytes.size(), &config, &decoder);
            if (init_result != MA_SUCCESS)
            {
                out_error = "failed to initialize vorbis decoder; " + FormatDecoderError(init_result);
                return false;
            }
            if (!DecodeAllFrames(decoder, decoded, out_error))
                return false;
            break;
        }

        default:
            out_error = "unknown asset codec " + std::to_string(static_cast<std::uint32_t>(asset.codec));
            return false;
        }

        if (decoded.frame_count != asset.frame_count ||
            decoded.channel_count != asset.channel_count ||
            decoded.sample_rate != asset.sample_rate)
        {
            out_error = "decoded format (" + std::to_string(decoded.frame_count) + " frames, " +
                        std::to_string(decoded.channel_count) + " ch, " + std::to_string(decoded.sample_rate) +
                        " Hz) does not match stored metadata (" + std::to_string(asset.frame_count) + " frames, " +
                        std::to_string(asset.channel_count) + " ch, " + std::to_string(asset.sample_rate) + " Hz)";
            return false;
        }

        out_buffer = std::move(decoded);
        return true;
    }

    std::string DumpAssetBank(const compiler::CompiledBank &compiled_bank, const AssetBank &asset_bank)
    {
        std::ostringstream stream;
        stream << "AssetBank\n";
        stream << "  buffers: " << asset_bank.buffers.size() << '\n';

        for (std::size_t asset_index = 0; asset_index < asset_bank.buffers.size(); ++asset_index)
        {
            const DecodedBuffer &buffer = asset_bank.buffers[asset_index];
            stream << "Asset[" << asset_index << "] "
                   << compiled_bank.GetAssetPath(static_cast<compiler::AssetId>(asset_index))
                   << '\n';
            stream << "  source: " << asset_bank.source_paths[asset_index].string() << '\n';
            stream << "  frames: " << buffer.frame_count << '\n';
            stream << "  channels: " << buffer.channel_count << '\n';
            stream << "  sampleRate: " << buffer.sample_rate << '\n';
            stream << "  samples: " << buffer.samples.size() << '\n';
        }

        return stream.str();
    }
} // namespace decl_audio::assets
