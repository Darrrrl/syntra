#pragma once
// CONTRACT FILE: MCP tool registry (docs/PLAN.md §5.4).
// Session A registers core tools; Session B registers UI tools and installs the UiBridge.
// Tools run on the message thread. Mutating tools are wrapped in one undo transaction
// named "AI: <tool name>" by the server, so a tool must not call beginNewTransaction itself.

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace syntra::mcp
{
struct ContentItem
{
    enum class Kind
    {
        Text,
        Image
    };

    Kind kind = Kind::Text;
    juce::String text;      // Kind::Text
    juce::MemoryBlock data; // Kind::Image (encoded bytes)
    juce::String mimeType;  // Kind::Image, e.g. "image/png"
};

struct ToolResult
{
    std::vector<ContentItem> content;
    juce::var structured; // optional JSON object (MCP structuredContent)
    bool isError = false;

    static ToolResult text (const juce::String&);
    static ToolResult json (const juce::var& object); // text content with the JSON + structuredContent
    static ToolResult error (const juce::String& message);
    static ToolResult image (const juce::Image&, const juce::String& caption = {});
};

struct Tool
{
    juce::String name;        // snake_case, unique
    juce::String description; // what it does, units, examples; written for an AI reader
    juce::var inputSchema;    // JSON schema object
    std::function<ToolResult (const juce::var& args)> run;
    bool mutating = false; // true: changes the project (undo transaction + AI log entry)
};

/** Message thread. Registering an existing name replaces it. */
void registerTool (Tool);
const std::vector<Tool>& getTools();
const Tool* findTool (const juce::String& name);

/** Implemented by Session B (app/ui) for UI tools. */
struct UiBridge
{
    virtual ~UiBridge() = default;
    /** Renders a panel ("channel_rack", "piano_roll", "playlist", "mixer", "browser", "main") to an image. */
    virtual juce::Image screenshot (const juce::String& panel) = 0;
    virtual void showPanel (const juce::String& panel) = 0;
    virtual void selectPattern (const juce::String& patternId) = 0;
};

void setUiBridge (UiBridge*); // nullptr to remove
UiBridge* getUiBridge();

/** Helper for building JSON schemas tersely: schemaObject ({ {"name", schemaString ("...")} }, {"name"}). */
juce::var schemaObject (std::initializer_list<std::pair<juce::String, juce::var>> properties, juce::StringArray required = {});
juce::var schemaString (const juce::String& description);
juce::var schemaNumber (const juce::String& description);
juce::var schemaInteger (const juce::String& description);
juce::var schemaBoolean (const juce::String& description);
juce::var schemaArray (const juce::var& itemSchema, const juce::String& description);
} // namespace syntra::mcp
