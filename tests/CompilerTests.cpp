#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

#include "../include/Decl_Audio/Decl_Audio.h"
#include "../src/compiler/CompiledBank.hpp"
#include "../src/compiler/Compiler.hpp"
#include "../src/core/Engine.hpp"

namespace
{
    bool Expect(bool condition, const char *message)
    {
        if (!condition)
        {
            std::cerr << "FAILED: " << message << '\n';
            return false;
        }

        return true;
    }

    std::filesystem::path GetFixturePath(const char *file_name)
    {
        return std::filesystem::path(__FILE__).parent_path() / "data" / file_name;
    }

    EngineConfig GetTestConfig()
    {
        EngineConfig config = GetDefaultConfig();
        config.backend = DECL_AUDIO_BACKEND_SILENT;
        return config;
    }

    bool TestValidFixtureCompilesAndLoads()
    {
        const std::filesystem::path fixture_path = GetFixturePath("ValidBehaviorBank.json");
        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::LoadCompiledBankFromJsonFile(fixture_path);

        if (!Expect(!compile_result.HasErrors(), "valid fixture should compile without errors"))
        {
            std::cerr << decl_audio::DumpDiagnostics(compile_result.diagnostics);
            return false;
        }

        if (!Expect(compile_result.bank.behaviors.size() == 3, "valid fixture should compile three behaviors"))
            return false;
        if (!Expect(compile_result.bank.programs.size() == 3, "valid fixture should compile three programs"))
            return false;
        if (!Expect(compile_result.bank.nodes.size() == 9, "valid fixture should compile nine nodes including root sequences"))
            return false;
        if (!Expect(compile_result.bank.asset_paths.size() == 2, "valid fixture should discover two unique referenced assets"))
            return false;
        if (!Expect(compile_result.bank.GetBehaviorTags(0).size() == 2, "footsteps behavior should intern two match tags"))
            return false;
        if (!Expect(compile_result.bank.GetBehaviorConditions(0).size() == 1, "footsteps behavior should compile one condition"))
            return false;
        if (!Expect(compile_result.bank.GetBehaviorTags(1).size() == 2, "idle behavior should intern two match tags"))
            return false;
        if (!Expect(compile_result.bank.GetBehaviorConditions(1).size() == 0, "idle behavior should compile zero conditions"))
            return false;
        if (!Expect(compile_result.bank.GetBehaviorTags(2).size() == 1, "resolver behavior should intern one match tag"))
            return false;
        if (!Expect(compile_result.bank.GetBehaviorConditions(2).size() == 1, "resolver behavior should compile one condition"))
            return false;

        const std::span<const decl_audio::compiler::CompiledNode> nodes = compile_result.bank.GetProgramNodes(0);
        if (!Expect(nodes[0].type == decl_audio::compiler::NodeType::Sequence, "first compiled node should be the implicit root sequence"))
            return false;
        if (!Expect(nodes[1].type == decl_audio::compiler::NodeType::OneShot, "second compiled node should be oneshot"))
            return false;
        if (!Expect(nodes[2].type == decl_audio::compiler::NodeType::Sequence, "third compiled node should be the authored sequence"))
            return false;
        if (!Expect(nodes[3].type == decl_audio::compiler::NodeType::Random, "fourth compiled node should be random"))
            return false;
        if (!Expect(nodes[4].type == decl_audio::compiler::NodeType::Loop, "fifth compiled node should be loop"))
            return false;

        const std::span<const decl_audio::compiler::CompiledNode> resolver_nodes = compile_result.bank.GetProgramNodes(2);
        if (!Expect(resolver_nodes.size() == 2, "resolver program should compile root sequence plus loop"))
            return false;
        if (!Expect(resolver_nodes[1].type == decl_audio::compiler::NodeType::Loop, "resolver program should compile to a loop leaf"))
            return false;

        auto config = GetTestConfig();

        decl_audio::Engine engine(config);
        if (!Expect(engine.LoadBehaviors(fixture_path.string().c_str()), "Engine::LoadBehaviors should accept the valid fixture"))
            return false;

        DeclAudioEngine *api_engine = nullptr;
        if (!Expect(CreateEngine(&config, &api_engine), "CreateEngine should succeed with a valid config"))
            return false;
        if (!Expect(api_engine != nullptr, "CreateEngine should initialize the engine handle"))
            return false;
        if (!Expect(LoadBehaviors(api_engine, fixture_path.string().c_str()), "C API LoadBehaviors should accept the valid fixture"))
        {
            DestroyEngine(api_engine);
            return false;
        }

        DestroyEngine(api_engine);

        std::cout << decl_audio::compiler::DumpCompiledBank(compile_result.bank);
        return true;
    }

    bool TestInvalidFixtureFailsLoudly()
    {
        const std::filesystem::path fixture_path = GetFixturePath("InvalidBehaviorBank.json");
        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::LoadCompiledBankFromJsonFile(fixture_path);

        if (!Expect(compile_result.HasErrors(), "invalid fixture should produce compiler errors"))
            return false;
        if (!Expect(!compile_result.diagnostics.empty(), "invalid fixture should emit diagnostics"))
            return false;

        const std::string diagnostics = decl_audio::DumpDiagnostics(compile_result.diagnostics);
        if (!Expect(diagnostics.find("duplicate behavior id 'movement.invalid'") != std::string::npos, "diagnostics should report duplicate ids"))
            return false;
        if (!Expect(diagnostics.find("oneshot nodes require exactly one asset") != std::string::npos, "diagnostics should report invalid oneshot asset counts"))
            return false;
        if (!Expect(diagnostics.find("random nodes require at least one asset") != std::string::npos, "diagnostics should report empty random asset lists"))
            return false;

        auto config = GetTestConfig();

        decl_audio::Engine engine(config);
        if (!Expect(!engine.LoadBehaviors(fixture_path.string().c_str()), "Engine::LoadBehaviors should reject the invalid fixture"))
            return false;

        DeclAudioEngine *api_engine = nullptr;
        if (!Expect(CreateEngine(&config, &api_engine), "CreateEngine should still succeed for the invalid fixture test"))
            return false;
        if (!Expect(!LoadBehaviors(api_engine, fixture_path.string().c_str()), "C API LoadBehaviors should reject the invalid fixture"))
        {
            DestroyEngine(api_engine);
            return false;
        }

        DestroyEngine(api_engine);

        std::cout << diagnostics;
        return true;
    }

    bool TestReservedRuntimeParamsNeedNoDeclarations()
    {
        const std::filesystem::path fixture_path = GetFixturePath("ParameterForwardingBehaviorBank.json");
        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::LoadCompiledBankFromJsonFile(fixture_path);

        if (!Expect(!compile_result.HasErrors(), "phase 7 fixture should compile without errors"))
        {
            std::cerr << decl_audio::DumpDiagnostics(compile_result.diagnostics);
            return false;
        }

        if (!Expect(compile_result.bank.parameter_name_to_id.empty(), "phase 7 fixture should not need any declared match parameters"))
            return false;

        return true;
    }

    bool TestSpatializationFixtureCompilesProgramSettings()
    {
        const std::filesystem::path fixture_path = GetFixturePath("SpatializationBehaviorBank.json");
        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::LoadCompiledBankFromJsonFile(fixture_path);

        if (!Expect(!compile_result.HasErrors(), "phase 7.5 spatialization fixture should compile without errors"))
        {
            std::cerr << decl_audio::DumpDiagnostics(compile_result.diagnostics);
            return false;
        }

        const decl_audio::compiler::CompiledProgram &mono_program = compile_result.bank.GetProgram(compile_result.bank.GetProgramId("spatial.mono"));
        if (!Expect(mono_program.spatialization.mode == decl_audio::compiler::SpatializationMode::Pan, "spatialized mono program should compile with pan mode"))
            return false;
        if (!Expect(mono_program.spatialization.min_distance == 1.0f, "spatialized mono program should retain minDistance"))
            return false;
        if (!Expect(mono_program.spatialization.max_distance == 5.0f, "spatialized mono program should retain maxDistance"))
            return false;
        if (!Expect(mono_program.spatialization.attenuation == decl_audio::compiler::AttenuationMode::Linear, "spatialized mono program should compile linear attenuation"))
            return false;

        const decl_audio::compiler::CompiledProgram &stereo_program = compile_result.bank.GetProgram(compile_result.bank.GetProgramId("spatial.stereo"));
        if (!Expect(stereo_program.spatialization.mode == decl_audio::compiler::SpatializationMode::Pan, "spatialized stereo program should compile with pan mode"))
            return false;

        return true;
    }

    bool TestSpatializationValidationFailsLoudly()
    {
        constexpr std::string_view kInvalidSpatializationSource = R"json(
{
  "behaviors": [
    {
      "id": "spatial.invalid.parse",
      "spatialization": {
        "minDistance": 1.0,
        "attenuation": "quadratic",
        "mode": "pan"
      },
      "program": [
        {
          "type": "oneshot",
          "asset": "audio/test_48_24_1ch.wav"
        }
      ]
    }
  ]
}
)json";

        const decl_audio::compiler::ParseResult parse_result = decl_audio::compiler::ParseAuthoringJson(kInvalidSpatializationSource, "SpatializationValidation.parse.json");
        if (!Expect(parse_result.HasErrors(), "invalid spatialization parse fixture should emit parse errors"))
            return false;

        const std::string parse_diagnostics = decl_audio::DumpDiagnostics(parse_result.diagnostics);
        if (!Expect(parse_diagnostics.find(".mode: is not a supported spatialization field") != std::string::npos, "spatialization diagnostics should report unsupported fields"))
            return false;
        if (!Expect(parse_diagnostics.find(".maxDistance: is required") != std::string::npos, "spatialization diagnostics should report missing maxDistance"))
            return false;
        if (!Expect(parse_diagnostics.find(".attenuation: has unsupported attenuation mode") != std::string::npos, "spatialization diagnostics should report unsupported attenuation"))
            return false;

        constexpr std::string_view kInvalidSpatializationRangeSource = R"json(
{
  "behaviors": [
    {
      "id": "spatial.invalid.compile",
      "spatialization": {
        "minDistance": 4.0,
        "maxDistance": 2.0,
        "attenuation": "linear"
      },
      "program": [
        {
          "type": "oneshot",
          "asset": "audio/test_48_24_1ch.wav"
        }
      ]
    }
  ]
}
)json";

        const decl_audio::compiler::ParseResult compile_parse_result = decl_audio::compiler::ParseAuthoringJson(kInvalidSpatializationRangeSource, "SpatializationValidation.compile.json");
        if (!Expect(!compile_parse_result.HasErrors(), "range validation fixture should parse before compile validation"))
            return false;

        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::CompileAuthoringDocument(compile_parse_result.document);
        if (!Expect(compile_result.HasErrors(), "invalid spatialization range fixture should emit compile errors"))
            return false;

        const std::string compile_diagnostics = decl_audio::DumpDiagnostics(compile_result.diagnostics);
        if (!Expect(compile_diagnostics.find("spatialization maxDistance must be > minDistance") != std::string::npos, "spatialization diagnostics should report invalid ranges"))
            return false;

        return true;
    }

    bool TestNestedNodeValidationAndLowering()
    {
        const std::filesystem::path fixture_path = GetFixturePath("NestedBehaviorBank.json");
        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::LoadCompiledBankFromJsonFile(fixture_path);

        if (!Expect(!compile_result.HasErrors(), "nested fixture should compile without errors"))
        {
            std::cerr << decl_audio::DumpDiagnostics(compile_result.diagnostics);
            return false;
        }

        const decl_audio::compiler::CompiledProgram &blend_program = compile_result.bank.GetProgram(compile_result.bank.GetProgramId("nested.blend_loops"));
        if (!Expect(blend_program.parameter_slot_count == 1, "blend program should compile one runtime parameter slot"))
            return false;
        if (!Expect(blend_program.max_concurrent_voices == 2, "blend program should reserve two concurrent voices"))
            return false;

        const std::span<const decl_audio::compiler::CompiledNode> blend_nodes = compile_result.bank.GetProgramNodes(blend_program.id);
        if (!Expect(blend_nodes.size() == 4, "blend program should compile root, blend, and two loop leaves"))
            return false;
        if (!Expect(blend_nodes[1].type == decl_audio::compiler::NodeType::Blend, "blend fixture should lower a blend node"))
            return false;
        if (!Expect(blend_nodes[1].parameter_slot == 0, "blend node should bind the first compact program slot"))
            return false;

        const decl_audio::compiler::CompiledProgram &select_program = compile_result.bank.GetProgram(compile_result.bank.GetProgramId("nested.select_blend_or_loop"));
        const std::span<const decl_audio::compiler::CompiledNode> select_nodes = compile_result.bank.GetProgramNodes(select_program.id);
        if (!Expect(select_nodes.size() == 6, "select fixture should compile root, select, blend subtree, and alternate loop"))
            return false;
        if (!Expect(select_nodes[1].type == decl_audio::compiler::NodeType::Select, "select fixture should lower a select node"))
            return false;
        if (!Expect(select_program.max_concurrent_voices == 2, "select fixture should budget to the loudest chosen subtree"))
            return false;

        constexpr std::string_view kInvalidNestedSource = R"json(
{
  "behaviors": [
    {
      "id": "nested.invalid",
      "program": [
        {
          "type": "blend",
          "children": [
            {
              "type": "loop",
              "asset": "audio/test_48_24_1ch.wav",
              "loopCount": -1
            }
          ]
        },
        {
          "type": "select",
          "children": []
        }
      ]
    }
  ]
}
)json";

        const decl_audio::compiler::ParseResult parse_result = decl_audio::compiler::ParseAuthoringJson(kInvalidNestedSource, "NestedValidation.invalid.json");
        if (!Expect(!parse_result.HasErrors(), "invalid nested validation fixture should parse before compile validation"))
            return false;

        const decl_audio::compiler::CompileResult invalid_compile_result = decl_audio::compiler::CompileAuthoringDocument(parse_result.document);
        if (!Expect(invalid_compile_result.HasErrors(), "invalid nested validation fixture should fail compilation"))
            return false;

        const std::string diagnostics = decl_audio::DumpDiagnostics(invalid_compile_result.diagnostics);
        if (!Expect(diagnostics.find("blend nodes require a parameter") != std::string::npos, "invalid blend should require a parameter binding"))
            return false;
        if (!Expect(diagnostics.find("blend nodes require exactly two children") != std::string::npos, "invalid blend should enforce child count"))
            return false;
        if (!Expect(diagnostics.find("select nodes require at least one child") != std::string::npos, "invalid select should require children"))
            return false;

        return true;
    }

    bool TestAudioConfigDefaultsAndValidation()
    {
        auto audio_config = GetDefaultConfig();

        if (!Expect(audio_config.sample_rate == 48000u, "default audio config should use the engine sample rate"))
            return false;
        if (!Expect(audio_config.output_channel_count == 2u, "default audio config should default to stereo output"))
            return false;
        if (!Expect(audio_config.callback_frame_count == 1024u, "default audio config should expose a callback block size"))
            return false;
        if (!Expect(audio_config.max_instances == 256u, "default audio config should expose the runtime voice capacity"))
            return false;
        if (!Expect(audio_config.max_block_frames == 4096u, "default audio config should reserve a bounded render block slack"))
            return false;
        if (!Expect(audio_config.backend == DECL_AUDIO_BACKEND_PLATFORM_DEFAULT, "default audio config should use the platform backend"))
            return false;

        audio_config.output_channel_count = 3;
        DeclAudioEngine *engine = nullptr;
        if (!Expect(!CreateEngine(&audio_config, &engine), "CreateEngine should reject unsupported audio channel counts"))
            return false;
        if (!Expect(engine == nullptr, "CreateEngine should leave the output engine pointer null on invalid audio config"))
            return false;

        audio_config = GetDefaultConfig();
        audio_config.max_instances = 0;
        if (!Expect(!CreateEngine(&audio_config, &engine), "CreateEngine should reject zero runtime voice capacity"))
            return false;
        if (!Expect(engine == nullptr, "CreateEngine should leave the output engine pointer null on invalid runtime capacity"))
            return false;

        audio_config = GetDefaultConfig();
        audio_config.max_block_frames = audio_config.callback_frame_count - 1;
        if (!Expect(!CreateEngine(&audio_config, &engine), "CreateEngine should reject runtime block capacities smaller than the callback size"))
            return false;
        if (!Expect(engine == nullptr, "CreateEngine should leave the output engine pointer null when block capacity is undersized"))
            return false;

        return true;
    }

    bool TestLoopCountOnNonLoopNodesWarns()
    {
        const std::filesystem::path fixture_path = GetFixturePath("LoopCountIgnoredBehaviorBank.json");
        const decl_audio::compiler::CompileResult compile_result = decl_audio::compiler::LoadCompiledBankFromJsonFile(fixture_path);
        const std::string diagnostics = decl_audio::DumpDiagnostics(compile_result.diagnostics);

        if (!Expect(!compile_result.HasErrors(), "ignored loopCount should warn, not fail compilation"))
        {
            std::cerr << diagnostics;
            return false;
        }
        if (!Expect(compile_result.diagnostics.size() == 3, "only the random, oneshot and sequence nodes should warn about loopCount"))
        {
            std::cerr << diagnostics;
            return false;
        }
        if (!Expect(diagnostics.find("warning: ") != std::string::npos, "ignored loopCount should be reported as a warning"))
            return false;
        if (!Expect(diagnostics.find("random nodes ignore loopCount") != std::string::npos, "diagnostics should report loopCount on random nodes"))
            return false;
        if (!Expect(diagnostics.find("oneshot nodes ignore loopCount") != std::string::npos, "diagnostics should report loopCount on oneshot nodes"))
            return false;
        if (!Expect(diagnostics.find("sequence nodes ignore loopCount") != std::string::npos, "diagnostics should report loopCount on structural nodes"))
            return false;

        return true;
    }
} // namespace

bool RunCompilerTests()
{
    if (!TestValidFixtureCompilesAndLoads())
        return false;

    if (!TestInvalidFixtureFailsLoudly())
        return false;

    if (!TestReservedRuntimeParamsNeedNoDeclarations())
        return false;

    if (!TestSpatializationFixtureCompilesProgramSettings())
        return false;

    if (!TestSpatializationValidationFailsLoudly())
        return false;

    if (!TestNestedNodeValidationAndLowering())
        return false;

    if (!TestAudioConfigDefaultsAndValidation())
        return false;

    if (!TestLoopCountOnNonLoopNodesWarns())
        return false;

    std::cout << "Compiler tests passed\n";
    return true;
}
