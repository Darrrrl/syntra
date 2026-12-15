#include "mcp/ToolRegistry.h"

#include <catch2/catch_test_macros.hpp>

using namespace syntra::mcp;

TEST_CASE ("Tools can be registered, replaced and found", "[mcp]")
{
    registerTool ({"test_echo", "Echoes its input", schemaObject ({{"text", schemaString ("Text to echo")}}, {"text"}),
                   [] (const juce::var& args) { return ToolResult::text (args["text"].toString()); }, false});
    const auto* t = findTool ("test_echo");
    REQUIRE (t != nullptr);
    auto r = t->run (juce::JSON::parse (R"({"text":"hi"})"));
    REQUIRE (r.content.size() == 1);
    CHECK (r.content[0].text == "hi");
    CHECK_FALSE (r.isError);

    const auto count = getTools().size();
    registerTool ({"test_echo", "v2", {}, [] (const juce::var&) { return ToolResult::error ("x"); }, true});
    CHECK (getTools().size() == count);
    CHECK (findTool ("test_echo")->run ({}).isError);
    CHECK (findTool ("missing") == nullptr);
}

TEST_CASE ("Schema helpers produce JSON schema objects", "[mcp]")
{
    auto s = schemaObject ({{"bpm", schemaNumber ("Tempo")}, {"steps", schemaArray (schemaBoolean ("on"), "Steps")}}, {"bpm"});
    const auto json = juce::JSON::toString (s, true);
    CHECK (json.contains ("\"type\": \"object\""));
    CHECK (json.contains ("\"required\": [\"bpm\"]"));
    CHECK (json.contains ("\"items\""));
}

TEST_CASE ("Image results are PNG encoded", "[mcp]")
{
    juce::Image img (juce::Image::ARGB, 8, 8, true);
    auto r = ToolResult::image (img, "caption");
    REQUIRE (r.content.size() == 2);
    CHECK (r.content[0].mimeType == "image/png");
    CHECK (r.content[0].data.getSize() > 8);
}
