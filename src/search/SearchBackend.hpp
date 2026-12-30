#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <functional>

namespace SearchBackend {

enum class EItemKind : uint8_t {
    App,
    Action,      // System menu command
    Menu,        // Submenu or link to a menu route
    Back,        // Back to parent menu
    Agent,       // AI Coding Agent chat launcher (/grok, /agy, etc.)
    Calculator,  // Instant arithmetic calculation
    File,        // File search result
    Provider,    // D-Bus search provider
};

struct SSearchItem {
    EItemKind   kind = EItemKind::Action;
    std::string id;
    std::string name;
    std::string description;
    std::string icon;
    std::string iconFont;     // nerd-font family for menu glyphs; empty = the detected icon font (OverviewRender::glyph)
    std::string category;     // "Apps", "System", "AI Agent", "Calculator", "Files", "Settings"
    std::string actionCommand;// shell command or executable
    std::string agentPrompt;  // an agent row's prompt: written to a 0600 file at activate(), never into actionCommand
    std::string filePath;     // absolute path for files
    uint64_t    fileSizeBytes = 0;
    std::string fileSizeStr;
    std::string fileModifiedStr;
    std::string fileTypeStr;  // e.g. "PDF Document", "C++ Source", "PNG Image"
    bool        canQuickLook = false;
    // A power or session action (Hyprdrive::Power::EAction, PowerRun.hpp); 0 =
    // not one. Its command is chosen when it runs, never kept in the row.
    uint8_t     power = 0;
};

// Lifecycle
void init();
void shutdown();

// The compositor supplies the live search:terminal and terminal settings.
// With neither set, the backend uses $TERMINAL or detects a terminal on PATH.
struct SHost {
    std::string (*terminalTemplate)() = nullptr;
    std::string (*appTerminal)()      = nullptr;
};
void setHost(const SHost& host);
std::string menuRootTitle();

// Forget every cached "is this program installed?" answer now rather than at
// the end of its few-second window (SearchBackend.cpp, resolveCached). For
// tests that change PATH, and harmless anywhere else.
void invalidateProgramLookups();

// Keystroke query across search providers.
void query(const std::string& text);

// Provider queries
bool isAgentQuery(const std::string& query);
std::vector<SSearchItem> searchAgents(const std::string& query);
// Installed agents with an available terminal, using the sentence as the prompt.
std::vector<SSearchItem> promptAllAgents(const std::string& prompt);
bool                     isGlyphIcon(const std::string& icon);
std::vector<SSearchItem> agentHelpItems();

// The chosen agent leads AI & Tools. Its prefix is stored in
// $XDG_CONFIG_HOME/hyprmosaic/default-agent (normally under ~/.config).
bool canBeDefaultAgent(const SSearchItem& item);
bool isDefaultAgent(const SSearchItem& item);
bool setDefaultAgent(const SSearchItem& item);
std::optional<SSearchItem> evaluateCalculator(const std::string& query);
// A prompt for an agent is typed into it by agent-run, never passed as an
// argument (SearchBackend.cpp, A PROMPT IS TYPED). Host-tested.
std::string agentRunner();
std::string writePromptFile(const std::string& prompt);
std::string withPromptFile(const std::string& command, const std::string& path);
std::vector<SSearchItem> searchMenu(const std::string& query, size_t limit = 10);
std::vector<SSearchItem> fileResults();
// SEARCH TAGS: a tagged result found again by its id, as its own provider
// would list it (none when it is gone).
std::optional<SSearchItem> fileItemForPath(const std::string& path);
std::optional<SSearchItem> menuItemForId(const std::string& id);

// One line of fd's output, split into what a Files & Folders row shows. fd
// prints a DIRECTORY with a trailing slash (`/home/u/Documents/`), and cutting
// that at its last '/' gave an empty name and the folder itself as its parent:
// every folder hit was an icon with no text (D6a). Trailing slashes go first;
// `path` is what is opened, `name` the row's title, `dir` its subtitle.
struct SFoundPath {
    std::string path, dir, name;
};
SFoundPath splitFoundPath(std::string line);
bool fileSearchBusy();

// Cache key for the row builder. Poll menu and default-agent changes every
// 250 ms, and refresh installed-program lookups on the resolver's TTL.
// Local default changes and asynchronous results take effect immediately.
uint64_t searchInputsGeneration();
void setResultsCallback(std::function<void()> cb);

// Menu hierarchy navigation
void navigateMenu(const std::string& routeId);
bool navigateMenuBack();
bool canNavigateMenuBack();
std::string menuCurrentRoute();
std::string menuCurrentRouteTitle();
void resetMenuRoute();

// Activate an item (runs command, launches agent, copies calc, or opens file)
bool activate(const SSearchItem& item);

// Quick Look (Sushi) state and actions
bool isSushiActive();
void toggleSushi(const std::string& filePath);
void closeSushi();
void updateSushiIfActive(const std::string& filePath);
bool isOverviewSushiWindow(const std::string& windowClass, uint32_t pid = 0);
// The previewer behind those (core/QuickLook), handed in by the plugin.
struct SQuickLookHost {
    std::function<void(const std::string&, bool)> show; // path, toggle
    std::function<void()>                         close;
    std::function<bool()>                         active;
    std::function<bool(const std::string&)>       isPreviewClass;
};
void setQuickLookHost(SQuickLookHost host);
std::vector<SSearchItem> recentFiles();

} // namespace SearchBackend
