#include "ui/Routing.h"

namespace syntra
{
namespace
{
    constexpr int kMaster = 0;
    constexpr float kQuietestSend = 0.001f;

    bool hasSoundRoute (const MixerInsert& insert)
    {
        const std::vector<Route> routes = insert.getRoutes();
        return std::any_of (routes.begin(), routes.end(), [] (const Route& route) { return !route.isSidechain(); });
    }

    void keepOutputDefined (MixerInsert insert, juce::UndoManager* undo)
    {
        if (!hasSoundRoute (insert))
        {
            insert.addRoute (kMaster, 0.0f, false, undo);
        }
    }

    std::multimap<int, int> getConnections (const Project& project, bool reversed)
    {
        std::multimap<int, int> connections;
        for (const MixerInsert& insert : project.getInserts())
        {
            for (const Route& route : insert.getRoutes())
            {
                const std::pair<int, int> connection (insert.getIndex(), route.getTargetInsert());
                connections.insert (reversed ? std::pair<int, int> (connection.second, connection.first) : connection);
            }
        }
        return connections;
    }

    std::set<int> follow (const std::multimap<int, int>& connections, int start)
    {
        std::set<int> found;
        std::vector<int> waiting{start};
        while (!waiting.empty())
        {
            const int current = waiting.back();
            waiting.pop_back();
            const auto [first, last] = connections.equal_range (current);
            for (std::multimap<int, int>::const_iterator next = first; next != last; ++next)
            {
                if (next->second != start && next->second != kMaster && found.insert (next->second).second)
                {
                    waiting.push_back (next->second);
                }
            }
        }
        return found;
    }
} // namespace

Route findRoute (const MixerInsert& insert, int target, bool isSidechain)
{
    if (!insert.isValid())
        return {};

    for (const Route& route : insert.getRoutes())
    {
        if (route.getTargetInsert() == target && route.isSidechain() == isSidechain)
            return route;
    }
    return {};
}

bool isRoutedTo (const MixerInsert& insert, int target)
{
    const Route route = findRoute (insert, target, false);
    if (route.isValid())
        return target != kMaster || route.getLevel() > 0.0f;

    return insert.isValid() && insert.getIndex() != kMaster && target == kMaster && !hasSoundRoute (insert);
}

float getSendLevel (const MixerInsert& insert, int target)
{
    const Route route = findRoute (insert, target, false);
    return route.isValid() ? route.getLevel() : kUnitySendLevel;
}

std::vector<int> getRouteTargets (const MixerInsert& insert)
{
    std::vector<int> targets;
    if (!insert.isValid())
        return targets;
    if (isRoutedTo (insert, kMaster))
    {
        targets.push_back (kMaster);
    }
    for (const Route& route : insert.getRoutes())
    {
        if (!route.isSidechain() && route.getTargetInsert() != kMaster)
        {
            targets.push_back (route.getTargetInsert());
        }
    }
    return targets;
}

std::set<int> findFeedingInserts (const Project& project, int insertIndex) { return follow (getConnections (project, true), insertIndex); }

std::set<int> findFedInserts (const Project& project, int insertIndex) { return follow (getConnections (project, false), insertIndex); }

void setRouted (MixerInsert insert, int target, bool shouldRoute, juce::UndoManager* undo)
{
    if (!insert.isValid() || insert.getIndex() == target || isRoutedTo (insert, target) == shouldRoute)
        return;

    Route existing = findRoute (insert, target, false);
    if (!shouldRoute)
    {
        if (existing.isValid())
        {
            insert.removeRoute (existing, undo);
        }
        keepOutputDefined (insert, undo);
        return;
    }
    if (existing.isValid())
    {
        existing.setLevel (kUnitySendLevel, undo);
        return;
    }

    if (isRoutedTo (insert, kMaster) && !hasSoundRoute (insert))
    {
        insert.addRoute (kMaster, kUnitySendLevel, false, undo);
    }
    const Route master = findRoute (insert, kMaster, false);
    insert.addRoute (target, kUnitySendLevel, false, undo);
    if (master.isValid() && master.getLevel() <= 0.0f)
    {
        insert.removeRoute (master, undo);
    }
}

void routeOnlyTo (MixerInsert insert, int target, juce::UndoManager* undo)
{
    if (!insert.isValid() || insert.getIndex() == target)
        return;

    setRouted (insert, target, true, undo);
    for (const Route& route : insert.getRoutes())
    {
        if (!route.isSidechain() && route.getTargetInsert() != target)
        {
            insert.removeRoute (route, undo);
        }
    }
}

void setSendLevel (MixerInsert insert, int target, float level, juce::UndoManager* undo)
{
    if (!isRoutedTo (insert, target))
        return;

    Route route = findRoute (insert, target, false);
    if (!route.isValid())
    {
        route = insert.addRoute (target, kUnitySendLevel, false, undo);
    }
    route.setLevel (juce::jmax (kQuietestSend, level), undo);
}

void setSidechained (MixerInsert insert, int target, bool shouldRoute, juce::UndoManager* undo)
{
    const Route existing = findRoute (insert, target, true);
    if (!insert.isValid() || existing.isValid() == shouldRoute)
        return;
    if (shouldRoute)
    {
        insert.addRoute (target, kUnitySendLevel, true, undo);
        return;
    }

    insert.removeRoute (existing, undo);
}
} // namespace syntra
