#include "args.hpp"

#include <fstream>
#include <string>
#include <vector>

#include "doctest/doctest.h"

// The launch lines Equinox writes (tests/fixtures/launch_contract_v1.tsv), the same file
// Equinox's LaunchLine tests read. This runner checks the rows for its own console.
//
// Row columns, TAB separated: name, console, rom file, title, cover, video, token, expected args.
namespace {

const char* const kConsole = "gbc";

struct Row {
    std::string name, console, romFile, title, cover, video, token, expected;
};

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> cols;
    size_t start = 0;
    for (;;) {
        size_t tab = line.find('\t', start);
        cols.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
        if (tab == std::string::npos) break;
        start = tab + 1;
    }
    return cols;
}

std::vector<Row> readRows(const char* path) {
    std::ifstream in(path);
    std::vector<Row> rows;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const auto c = splitTabs(line);
        if (c.size() != 8) continue;
        rows.push_back(Row{c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]});
    }
    return rows;
}

// Splits a line the way libnx builds argv: spaces separate, double quotes group and are dropped.
std::vector<std::string> splitLine(const std::string& line) {
    std::vector<std::string> out;
    std::string arg;
    bool quoted = false, any = false;
    for (char c : line + " ") {
        if (c == '"') {
            quoted = !quoted;
            any = true;
        } else if (c == ' ' && !quoted) {
            if (any) out.push_back(arg);
            arg.clear();
            any = false;
        } else {
            arg += c;
            any = true;
        }
    }
    return out;
}

}  // namespace

TEST_CASE("launch contract rows for this runner parse as Equinox wrote them") {
    const auto rows = readRows(EQX_LAUNCH_FIXTURES);
    int checked = 0;
    for (const Row& row : rows) {
        if (row.console != kConsole) continue;
        ++checked;
        CAPTURE(row.name);

        // argv as the runner gets it: the runner's own path first, then Equinox's arguments.
        const auto words = splitLine("\"sdmc:/switch/equinox-gambatte.nro\" " + row.expected);
        std::vector<const char*> argv;
        for (const std::string& word : words) argv.push_back(word.c_str());

        auto a = parseArgs(static_cast<int>(argv.size()), argv.data());
        REQUIRE(a);
        CHECK(a->protocol == kProtocolVersion);
        CHECK(a->rom == "sdmc:/equinox/roms/" + std::string(kConsole) + "/" + row.romFile);
        CHECK(a->title == sanitizeArg(row.title));
        CHECK(a->saves == "sdmc:/equinox/saves/" + std::string(kConsole));
        CHECK(a->states == "sdmc:/equinox/states/" + std::string(kConsole));
        CHECK(a->returnPath == "sdmc:/switch/Equinox.nro");
        CHECK(a->resumeToken == row.token);
        CHECK(a->cover == row.cover);
        CHECK(a->video == row.video);
    }
    // The gbc rows in launch_contract_v1.tsv: plain, cover and video, quotes, "--" in a name.
    CHECK(checked == 3);
}
