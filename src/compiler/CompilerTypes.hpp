#pragma once

#include "../core/Diagnostics.hpp"

#include <cstdint>
#include <limits>

namespace decl_audio::compiler
{
    using BehaviorId = std::uint32_t;
    using ProgramId = std::uint32_t;
    using NodeId = std::uint32_t;
    using TagId = std::uint32_t;
    using ParameterId = std::uint32_t;
    using AssetId = std::uint32_t;

    constexpr NodeId kInvalidNodeId = std::numeric_limits<NodeId>::max();
    constexpr std::uint16_t kInvalidParameterSlot = std::numeric_limits<std::uint16_t>::max();

    enum class ComparisonOp : std::uint8_t
    {
        Less,
        LessOrEqual,
        Equal,
        GreaterOrEqual,
        Greater
    };

    enum class SpatializationMode : std::uint8_t
    {
        None,
        Pan
    };

    enum class AttenuationMode : std::uint8_t
    {
        Linear
    };

    enum class NodeType : std::uint8_t
    {
        Sequence,
        Select,
        Blend,
        OneShot,
        Loop,
        Random
    };

    enum class StopMode : std::uint8_t
    {
        Immediate, // fade out over stop_fade_frames, skip any remaining sequence children
        Graceful,  // finish current loop pass, advance sequence normally
    };

    using ContainerType = NodeType;

    // How an asset's audio is stored inside a built .dacbank. Values are part of the bank file format.
    enum class AssetCodec : std::uint32_t
    {
        PcmF32 = 0, // raw interleaved float32
        Vorbis = 1, // Ogg Vorbis stream
    };

    // Per-bank encoding settings, applied when a bank is built (Validator `build`).
    struct AssetEncoding final
    {
        AssetCodec codec = AssetCodec::PcmF32;
        float vorbis_quality = 0.5f; // libvorbis VBR quality, -0.1 .. 1.0
    };
} // namespace decl_audio::compiler
