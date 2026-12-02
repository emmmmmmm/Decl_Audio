#pragma once

#include "CompilerTypes.hpp"

#include <string>
#include <vector>

namespace decl_audio::compiler
{
    struct AuthoringCondition final
    {
        decl_audio::SourceLocation location;
        std::string parameter;
        ComparisonOp op = ComparisonOp::Equal;
        float literal = 0.0f;
    };

    struct AuthoringNode final
    {
        decl_audio::SourceLocation location;
        NodeType type = NodeType::OneShot;
        std::vector<std::string> assets;
        std::vector<AuthoringNode> children;
        std::string parameter;
        float volume = 1.0f;
        std::int32_t loop_count = 0;
    };

    struct AuthoringSpatializationSettings final
    {
        decl_audio::SourceLocation location;
        SpatializationMode mode = SpatializationMode::None;
        float min_distance = 0.0f;
        float max_distance = 0.0f;
        AttenuationMode attenuation = AttenuationMode::Linear;
    };

    struct AuthoringBehavior final
    {
        decl_audio::SourceLocation location;
        std::string id;
        std::vector<std::string> match_tags;
        std::vector<AuthoringCondition> match_conditions;
        std::vector<AuthoringNode> program;
        std::vector<std::string> parameters;
        AuthoringSpatializationSettings spatialization;
        StopMode stop_mode = StopMode::Graceful;
        float stop_fade_ms = 50.0f;
        float start_fade_ms = 0.0f;
    };

    struct AuthoringDocument final
    {
        std::vector<AuthoringBehavior> behaviors;
        AssetEncoding asset_encoding;
    };
} // namespace decl_audio::compiler
