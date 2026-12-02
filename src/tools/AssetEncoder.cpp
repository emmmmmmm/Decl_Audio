// No pch.h — tool-only code shared by the Validator and tests.

#include "AssetEncoder.hpp"

#include <vorbis/vorbisenc.h>

#include <algorithm>
#include <cstring>

namespace decl_audio::tools
{
    namespace
    {
        constexpr int kVorbisStreamSerial = 1; // fixed so identical input produces identical bank files
        constexpr std::uint64_t kEncodeChunkFrames = 4096;

        void AppendPage(const ogg_page &page, std::vector<std::uint8_t> &out)
        {
            out.insert(out.end(), page.header, page.header + page.header_len);
            out.insert(out.end(), page.body, page.body + page.body_len);
        }

        [[nodiscard]] bool EncodePcm(const assets::DecodedBuffer &buffer, assets::EncodedAsset &out_asset)
        {
            out_asset.codec = compiler::AssetCodec::PcmF32;
            out_asset.bytes.resize(buffer.samples.size() * sizeof(float));
            if (!buffer.samples.empty())
                std::memcpy(out_asset.bytes.data(), buffer.samples.data(), out_asset.bytes.size());
            return true;
        }

        [[nodiscard]] bool EncodeVorbis(const assets::DecodedBuffer &buffer,
                                        float quality,
                                        assets::EncodedAsset &out_asset,
                                        std::string &out_error)
        {
            vorbis_info info;
            vorbis_info_init(&info);
            const int init_result = vorbis_encode_init_vbr(&info,
                                                           static_cast<long>(buffer.channel_count),
                                                           static_cast<long>(buffer.sample_rate),
                                                           quality);
            if (init_result != 0)
            {
                vorbis_info_clear(&info);
                out_error = "vorbis_encode_init_vbr failed with " + std::to_string(init_result) +
                            " (channels=" + std::to_string(buffer.channel_count) +
                            ", rate=" + std::to_string(buffer.sample_rate) + ")";
                return false;
            }

            vorbis_comment comment;
            vorbis_comment_init(&comment);
            vorbis_comment_add_tag(&comment, "ENCODER", "Decl_Audio");

            vorbis_dsp_state dsp;
            vorbis_block block;
            vorbis_analysis_init(&dsp, &info);
            vorbis_block_init(&dsp, &block);

            ogg_stream_state stream;
            ogg_stream_init(&stream, kVorbisStreamSerial);

            std::vector<std::uint8_t> &bytes = out_asset.bytes;
            bytes.clear();

            ogg_page page;
            ogg_packet packet;

            {
                ogg_packet header, header_comment, header_code;
                vorbis_analysis_headerout(&dsp, &comment, &header, &header_comment, &header_code);
                ogg_stream_packetin(&stream, &header);
                ogg_stream_packetin(&stream, &header_comment);
                ogg_stream_packetin(&stream, &header_code);
                // Headers must sit on their own pages, before any audio data.
                while (ogg_stream_flush(&stream, &page) != 0)
                    AppendPage(page, bytes);
            }

            auto drain = [&]()
            {
                while (vorbis_analysis_blockout(&dsp, &block) == 1)
                {
                    vorbis_analysis(&block, nullptr);
                    vorbis_bitrate_addblock(&block);
                    while (vorbis_bitrate_flushpacket(&dsp, &packet) != 0)
                    {
                        ogg_stream_packetin(&stream, &packet);
                        while (ogg_stream_pageout(&stream, &page) != 0)
                            AppendPage(page, bytes);
                    }
                }
            };

            const std::uint32_t channels = buffer.channel_count;
            std::uint64_t frame = 0;
            while (frame < buffer.frame_count)
            {
                const std::uint64_t chunk = std::min(kEncodeChunkFrames, buffer.frame_count - frame);
                float **planes = vorbis_analysis_buffer(&dsp, static_cast<int>(chunk));
                const float *src = buffer.samples.data() + static_cast<std::size_t>(frame * channels);
                for (std::uint64_t i = 0; i < chunk; ++i)
                    for (std::uint32_t c = 0; c < channels; ++c)
                        planes[c][i] = src[i * channels + c];
                vorbis_analysis_wrote(&dsp, static_cast<int>(chunk));
                drain();
                frame += chunk;
            }

            vorbis_analysis_wrote(&dsp, 0); // end of stream
            drain();
            while (ogg_stream_flush(&stream, &page) != 0)
                AppendPage(page, bytes);

            ogg_stream_clear(&stream);
            vorbis_block_clear(&block);
            vorbis_dsp_clear(&dsp);
            vorbis_comment_clear(&comment);
            vorbis_info_clear(&info);

            out_asset.codec = compiler::AssetCodec::Vorbis;
            return true;
        }
    } // namespace

    bool EncodeAsset(const assets::DecodedBuffer &buffer,
                     const compiler::AssetEncoding &encoding,
                     assets::EncodedAsset &out_asset,
                     std::string &out_error)
    {
        out_asset.frame_count = buffer.frame_count;
        out_asset.channel_count = buffer.channel_count;
        out_asset.sample_rate = buffer.sample_rate;

        // An empty Vorbis stream gains nothing and some decoders reject it; store empty assets as PCM.
        if (buffer.frame_count == 0)
            return EncodePcm(buffer, out_asset);

        switch (encoding.codec)
        {
        case compiler::AssetCodec::PcmF32:
            return EncodePcm(buffer, out_asset);
        case compiler::AssetCodec::Vorbis:
            return EncodeVorbis(buffer, encoding.vorbis_quality, out_asset, out_error);
        }

        out_error = "unknown asset codec " + std::to_string(static_cast<std::uint32_t>(encoding.codec));
        return false;
    }

    std::vector<assets::EncodedAsset> EncodeAssetBank(const compiler::CompiledBank &compiled_bank,
                                                      const assets::AssetBank &asset_bank,
                                                      std::vector<Diagnostic> &out_diagnostics)
    {
        std::vector<assets::EncodedAsset> encoded(asset_bank.buffers.size());
        for (std::size_t i = 0; i < asset_bank.buffers.size(); ++i)
        {
            std::string error;
            if (!EncodeAsset(asset_bank.buffers[i], compiled_bank.asset_encoding, encoded[i], error))
            {
                const std::string object_path = "asset[" + std::to_string(i) + "] " +
                                                compiled_bank.GetAssetPath(static_cast<compiler::AssetId>(i));
                out_diagnostics.push_back(MakeError("<encoder>", object_path, error));
            }
        }
        return encoded;
    }
} // namespace decl_audio::tools
