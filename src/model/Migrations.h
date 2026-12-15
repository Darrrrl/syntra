#pragma once
// CONTRACT FILE: project schema versioning. Every schema change bumps kSchemaVersion and adds
// a migration step in Migrations.cpp.

#include <juce_data_structures/juce_data_structures.h>

namespace syntra
{
inline constexpr int kSchemaVersion = 1;

/** Upgrades a PROJECT tree in place to kSchemaVersion. Fails for unknown/newer versions. */
juce::Result migrateProject (juce::ValueTree& project);
} // namespace syntra
