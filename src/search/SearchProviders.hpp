#pragma once

#include <cstdint>
#include <chrono>
#include <string>
#include <vector>

// OVERVIEW_CPP_SPEC §13.7 X19. The GNOME half of the search: an
// org.gnome.Shell.SearchProvider2 client, so an app that ships a provider is
// searchable without a line of code here.
//
// A slow provider must never block the overview. D-Bus calls run on a worker
// with a reply deadline, and the render thread takes a snapshot of the results.
namespace SearchProviders {
    struct SProvider {
        std::string desktopId;  // DesktopId= minus .desktop
        std::string busName;    // BusName=
        std::string objectPath; // ObjectPath=
        int         version = 2;
    };

    struct SResult {
        std::string providerBus;
        std::string providerDesktopId;
        std::string id;
        std::string name;
        std::string description;
        std::string icon;          // icon NAME or absolute path; feed to AppSearch::resolveIconPath
        std::string clipboardText; // Calculator returns the bare answer here
        size_t      providerRank = 0;
        // X20: carried over from the previous query while this provider's answer
        // for the current one is still in flight.
        bool        stale = false;
    };

    // Scans both search-providers dirs on first call.
    const std::vector<SProvider>& providers();
    void                          refresh();

    // Query only providers already running. A new query cancels the previous
    // generation's requests. Empty input clears the results.
    void query(const std::string& text);

    // Snapshot of whatever has answered so far for the newest query, ordered by
    // provider then by the provider's own ranking. Safe to call every frame.
    std::vector<SResult> results();

    // Explicitly choosing a result may start its application via ActivateResult.
    void activate(const SResult& result, const std::string& queryText);

    // Stops the worker. Idempotent; safe if never started, and safe after a
    // worker that ended on its own because there was no session bus.
    void shutdown();

    // How many times the worker found no session bus (sd_bus_open_user
    // failed). With no bus there are simply no provider rows; nothing throws.
    uint64_t busFailures();

    // After a failed connect, the next attempt waits this long (default 5 s).
    // For tests/unit/search_providers_nobus_test.cpp, which sets 0 to drive the
    // worker through many start/fail/join cycles in a second.
    void setBusRetry(std::chrono::milliseconds retry);
}
