#include "model/Migrations.h"

#include "model/Ids.h"

namespace syntra
{
juce::Result migrateProject (juce::ValueTree& project)
{
    if (!project.hasType (ids::PROJECT))
        return juce::Result::fail ("Not a SYNTRA project (root element is '" + project.getType().toString() + "')");

    const int version = project.getProperty (ids::schemaVersion, 0);

    if (version > kSchemaVersion)
        return juce::Result::fail ("This project was saved by a newer SYNTRA version (schema " + juce::String (version) +
                                   ", this build supports " + juce::String (kSchemaVersion) + "). Please update SYNTRA.");

    if (version < 1)
        return juce::Result::fail ("Unknown project schema version " + juce::String (version));

    // Future steps go here, e.g.:
    // if (version < 2) { ...transform tree...; project.setProperty (ids::schemaVersion, 2, nullptr); }

    project.setProperty (ids::schemaVersion, kSchemaVersion, nullptr);
    return juce::Result::ok();
}
} // namespace syntra
