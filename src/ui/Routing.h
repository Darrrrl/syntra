#pragma once

#include "model/Model.h"

#include <set>

namespace syntra
{
constexpr float kUnitySendLevel = 0.8f;

Route findRoute (const MixerInsert& insert, int target, bool isSidechain);
bool isRoutedTo (const MixerInsert& insert, int target);
float getSendLevel (const MixerInsert& insert, int target);
std::vector<int> getRouteTargets (const MixerInsert& insert);

std::set<int> findFeedingInserts (const Project& project, int insertIndex);
std::set<int> findFedInserts (const Project& project, int insertIndex);

void setRouted (MixerInsert insert, int target, bool shouldRoute, juce::UndoManager* undo);
void routeOnlyTo (MixerInsert insert, int target, juce::UndoManager* undo);
void setSendLevel (MixerInsert insert, int target, float level, juce::UndoManager* undo);
void setSidechained (MixerInsert insert, int target, bool shouldRoute, juce::UndoManager* undo);
} // namespace syntra
