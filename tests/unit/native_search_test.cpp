// Host test for System menu filtering and terminal selection. The backend
// test exercises the same paths with stand-in executables.
#include "NativeSearch.hpp"

#include <cstdio>
#include <map>
#include <string>

using namespace Hyprdrive::NativeSearch;

static int g_checks = 0, g_failed = 0;
#define CHECK(c)                                                                                                                                                                   \
    do {                                                                                                                                                                           \
        ++g_checks;                                                                                                                                                                \
        if (!(c)) {                                                                                                                                                                \
            ++g_failed;                                                                                                                                                            \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                                                                               \
        }                                                                                                                                                                          \
    } while (0)

int main() {
    // ---- leadingProgram
    CHECK(leadingProgram("loginctl lock-session") == "loginctl");
    CHECK(leadingProgram("  FOO=1 BAR='a b' exec setsid grim -g x") == "grim");
    CHECK(leadingProgram("xdg-open --x; echo") == "xdg-open");
    CHECK(leadingProgram("'/opt/my tools/run' --go") == "/opt/my tools/run");
    CHECK(leadingProgram("uwsm-app -- foot") == "foot");
    CHECK(leadingProgram("env LANG=C kitty") == "kitty");
    CHECK(leadingProgram("$EDITOR file").empty());
    CHECK(leadingProgram("(cd /tmp && ls)").empty());
    CHECK(leadingProgram("cd ~ && make").empty());
    CHECK(leadingProgram("[[ -f x ]] && y").empty());
    CHECK(leadingProgram("").empty());
    CHECK(leadingProgram("PATH=/x/y:/z").empty()); // only an assignment

    std::map<std::string, std::string> have = {
        {"kitty", "/usr/bin/kitty"}, {"foot", "/usr/bin/foot"}, {"ghostty", "/usr/bin/ghostty"}, {"myterm", "/opt/myterm"}, {"grim", "/usr/bin/grim"},
    };
    const FResolve R = [&](std::string_view n) {
        const auto IT = have.find(std::string{n});
        return IT == have.end() ? std::string{} : IT->second;
    };

    CHECK(actionRunnable("grim -g x", R));
    CHECK(!actionRunnable("hyprlock", R));
    CHECK(actionRunnable("cd ~ && whatever", R)); // syntax we do not model: shown
    CHECK(requirementsMet({"grim"}, R));
    CHECK(!requirementsMet({"grim", "slurp"}, R));

    // ---- terminals
    // search:terminal wins; a bare name gets its own separator.
    auto t = chooseTerminal("foot", "kitty", "ghostty", R);
    CHECK(t.ok() && t.line == "foot --" && t.source == "search:terminal");
    CHECK(t.wrap("'/bin/claude' -- 'x'") == "foot -- '/bin/claude' -- 'x'");
    // {cmd} is used verbatim.
    t = chooseTerminal("myterm --hold -x {cmd} --tail", "", "", R);
    CHECK(t.placeholder && t.wrap("a 'b'") == "myterm --hold -x a 'b' --tail");
    // A configured terminal that is not installed falls through.
    t = chooseTerminal("wezterm", "", "ghostty", R);
    CHECK(t.line == "ghostty -e" && t.source == "$TERMINAL");
    // plugin:hyprmosaic:terminal before $TERMINAL; a user-given -e is not doubled.
    t = chooseTerminal("", "ghostty -e", "foot", R);
    CHECK(t.line == "ghostty -e" && t.source == "terminal");
    // kitty takes the program as plain positionals.
    t = chooseTerminal("", "", "kitty", R);
    CHECK(t.line == "kitty");
    // An unknown terminal gets the common -e.
    have["zterm"] = "/usr/bin/zterm";
    t = chooseTerminal("zterm", "", "", R);
    CHECK(t.line == "zterm -e");
    // Detection order: xdg-terminal-exec first, then kitty...
    t = chooseTerminal("", "", "", R);
    CHECK(t.line == "kitty" && t.source == "auto:kitty");
    have["xdg-terminal-exec"] = "/usr/bin/xdg-terminal-exec";
    t = chooseTerminal("", "", "", R);
    CHECK(t.line == "xdg-terminal-exec");
    // Nothing at all: not ok, and every agent row is then hidden.
    have.clear();
    CHECK(!chooseTerminal("", "", "", R).ok());

    // ---- each System row names the tools it needs
    for (const auto& ROW : systemRows()) {
        CHECK(!ROW.needs.empty());
        CHECK(!ROW.action.empty() && ROW.id.starts_with("system."));
        CHECK(!ROW.icon.empty() && !ROW.label.empty());
    }

    std::printf("%d/%d checks passed\n", g_checks - g_failed, g_checks);
    return g_failed == 0 ? 0 : 1;
}
