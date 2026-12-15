#include "ui/DemoProject.h"
#include "ui/Routing.h"

#include <catch2/catch_test_macros.hpp>

using namespace syntra;

TEST_CASE ("Mixer tracks play through the master until routed elsewhere", "[ui][routing]")
{
    const std::unique_ptr<Project> project = createDemoProject();
    juce::UndoManager* undo = &project->getUndoManager();
    MixerInsert insert = project->getInsert (1);
    CHECK (getRouteTargets (insert) == std::vector<int>{0});

    setRouted (insert, 2, true, undo);
    CHECK (getRouteTargets (insert) == std::vector<int>{0, 2});
    setRouted (insert, 0, false, undo);
    CHECK (getRouteTargets (insert) == std::vector<int>{2});
    setRouted (insert, 2, false, undo);
    CHECK (getRouteTargets (insert).empty());
    REQUIRE (insert.getRoutes().size() == 1);
    CHECK (insert.getRoutes().front().getLevel() <= 0.0f);

    setRouted (insert, 3, true, undo);
    CHECK (getRouteTargets (insert) == std::vector<int>{3});
    CHECK (insert.getRoutes().size() == 1);
    setRouted (insert, 0, true, undo);
    CHECK (getRouteTargets (insert) == std::vector<int>{0, 3});
    routeOnlyTo (insert, 0, undo);
    CHECK (getRouteTargets (insert) == std::vector<int>{0});
    CHECK (getRouteTargets (project->getInsert (0)).empty());
}

TEST_CASE ("Send levels keep the connection", "[ui][routing]")
{
    const std::unique_ptr<Project> project = createDemoProject();
    MixerInsert insert = project->getInsert (1);
    setSendLevel (insert, 0, 0.5f, nullptr);
    CHECK (juce::approximatelyEqual (getSendLevel (insert, 0), 0.5f));
    setSendLevel (insert, 0, 0.0f, nullptr);
    CHECK (isRoutedTo (insert, 0));
    setSendLevel (insert, 2, 0.5f, nullptr);
    CHECK_FALSE (isRoutedTo (insert, 2));
}

TEST_CASE ("Tracks that would form a circle are found", "[ui][routing]")
{
    const std::unique_ptr<Project> project = createDemoProject();
    setRouted (project->getInsert (1), 2, true, nullptr);
    setSidechained (project->getInsert (2), 3, true, nullptr);
    CHECK (findFeedingInserts (*project, 3) == std::set<int>{1, 2});
    CHECK (findFeedingInserts (*project, 1).empty());
    CHECK (findFedInserts (*project, 1) == std::set<int>{2, 3});

    CHECK_FALSE (isRoutedTo (project->getInsert (2), 3));
    CHECK (isRoutedTo (project->getInsert (2), 0));
    setSidechained (project->getInsert (2), 3, false, nullptr);
    CHECK (findFeedingInserts (*project, 3).empty());
}
