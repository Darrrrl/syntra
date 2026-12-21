#pragma once

#include "ui/UiContext.h"

namespace syntra::trackpad
{
// AppKit's normalized trackpad coordinates start at the bottom left.
inline int zone (double x, double y) { return (y < 0.5 ? 2 : 0) + (x >= 0.5 ? 1 : 0); }

inline float velocity (float pressure, float sensitivity)
{
    const auto force = juce::jlimit (0.0f, 1.0f, pressure * sensitivity);
    return 0.08f + 0.92f * std::sqrt (force);
}

using Mapping = std::array<juce::String, 4>;
Mapping addKit (UiContext& context);
std::unique_ptr<juce::DocumentWindow> createWindow (UiContext& context, juce::Component& owner);
} // namespace syntra::trackpad
