// syntra-cli: headless tools (render, MCP server, ...). M0: version and help only.

#include <juce_core/juce_core.h>

#include <iostream>

namespace
{
void printHelp()
{
    std::cout << "SYNTRA command line tool " << SYNTRA_VERSION << "\n\n"
              << "Usage:\n"
              << "  syntra-cli --version            Print the version\n"
              << "  syntra-cli --help               Show this help\n"
              << "\nComing in M1: render <project.snt> <out.wav>, serve-mcp\n";
}
} // namespace

int main (int argc, char* argv[])
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    if (args.contains ("--version") || args.contains ("-v"))
    {
        std::cout << "syntra-cli " << SYNTRA_VERSION << "\n";
        return 0;
    }

    if (args.isEmpty() || args.contains ("--help") || args.contains ("-h"))
    {
        printHelp();
        return 0;
    }

    std::cerr << "Unknown command: " << args.joinIntoString (" ") << "\n\n";
    printHelp();
    return 1;
}
