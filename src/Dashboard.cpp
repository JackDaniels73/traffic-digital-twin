#include "Dashboard.hpp"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <sstream>
#include <vector>

#ifdef __linux__
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace {

// ANSI terminal colors
const char* RESET = "\033[0m";
const char* BOLD = "\033[1m";
const char* DIM = "\033[2m";
const char* RED = "\033[31m";
const char* GREEN = "\033[32m";
const char* YELLOW = "\033[33m";
const char* RED_BG = "\033[41;97m";
const char* GREEN_BG = "\033[42;30m";

// Each vehicle's color, by tag (A, B, C)
const char* tagColor(char tag) {
    switch (tag) {
        case 'A': return "\033[1;36m"; // cyan
        case 'B': return "\033[1;33m"; // yellow
        default:  return "\033[1;35m"; // magenta
    }
}

// A screen line that knows its visible width (without the ANSI codes),
// so columns can be aligned.
struct Line {
    std::string text;
    int width = 0;

    Line& add(const std::string& s, const char* color = nullptr) {
        if (color) text += color;
        text += s;
        if (color) text += RESET;
        for (unsigned char c : s)
            if ((c & 0xC0) != 0x80) ++width; // count characters, not UTF-8 bytes
        return *this;
    }
    Line& spaces(int n) {
        if (n > 0) add(std::string(n, ' '));
        return *this;
    }
    Line& to(int column) { return spaces(column - width); }
    Line& append(const Line& other) {
        text += other.text;
        width += other.width;
        return *this;
    }
};

std::string centered(const std::string& s, int width) {
    int free = width - static_cast<int>(s.size());
    if (free <= 0) return s.substr(0, width);
    int left = free / 2;
    return std::string(left, ' ') + s + std::string(free - left, ' ');
}

std::string baseStreet(const std::string& name) {
    auto pos = name.find("_rev");
    return (pos == std::string::npos) ? name : name.substr(0, pos);
}

std::string clockTime() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", &tm);
    return buf;
}

int terminalColumns() {
#ifdef __linux__
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) return ws.ws_col;
#endif
    return 100;
}

} // namespace

Dashboard::~Dashboard() {
    if (!firstFrame) std::cout << "\033[?25h" << std::flush; // show the cursor again
}

void Dashboard::update(const std::string& message) {
    std::lock_guard<std::mutex> lock(mtx);
    events.push_back(clockTime() + "  " + message);
    while (events.size() > MAX_EVENTS) events.pop_front();
}

void Dashboard::render(const SimulationState& s) {
    std::lock_guard<std::mutex> lock(mtx);
    ++frame;
    bool blinkOn = (frame / 2) % 2 == 0; // on-screen blink rhythm

    const int CELL = 9;

    // --- One street on the map: free / occupied / closed ---
    auto cell = [&](const std::string& street) {
        Line l;
        bool closed = std::find(s.closedStreets.begin(), s.closedStreets.end(), street) != s.closedStreets.end();
        std::string tags;
        for (const auto& v : s.vehicles)
            if (baseStreet(v.street) == street) tags += v.tag;

        if (closed) {
            l.add(centered(street + " CLOSED", CELL), blinkOn ? RED_BG : RED);
        } else if (!tags.empty()) {
            l.add(centered(street + " [" + tags + "]", CELL), tagColor(tags[0]));
        } else {
            l.add(centered(street, CELL), DIM);
        }
        return l;
    };

    // Intersections with a traffic light are colored by its state
    auto node = [&](Line& l, const std::string& name) {
        if (name == "I1") l.add(name, s.lightI1Green ? GREEN_BG : RED_BG);
        else if (name == "I4") l.add(name, s.lightI4Green ? GREEN_BG : RED_BG);
        else l.add(name, BOLD);
    };

    auto barrier = [&](Line& l, const std::string& name, bool open) {
        l.add(name, BOLD).add(" ");
        l.add(open ? "OPEN  " : "closed", open ? GREEN : DIM);
    };

    // Map oriented like the diorama seen from the laptop (9 rows tall):
    //
    //   B1 -[S1]- I1 -[S2]- I2
    //              |         |
    //              |         |
    //              |         |
    //            [S5]      [S3]
    //              |         |
    //              |         |
    //              |         |
    //   B2 -[S6]- I4 -[S4]- I3
    const int COL_LEFT = 23;   // column of the I1/I4 vertical road
    const int COL_RIGHT = 38;  // column of the I2/I3 vertical road

    auto horizontalRow = [&](const std::string& b, bool bOpen, const std::string& s1,
                             const std::string& mid, const std::string& s2, const std::string& end) {
        Line l;
        l.spaces(1);
        barrier(l, b, bOpen);
        l.add(" -", DIM).append(cell(s1)).add("- ", DIM);
        node(l, mid);
        l.add(" -", DIM).append(cell(s2)).add("- ", DIM);
        node(l, end);
        return l;
    };
    auto verticalRow = [&]() {
        Line l;
        l.to(COL_LEFT).add("|", DIM).to(COL_RIGHT).add("|", DIM);
        return l;
    };
    auto cellRow = [&]() {
        Line l;
        l.to(COL_LEFT - CELL / 2).append(cell("S5"));
        l.to(COL_RIGHT - CELL / 2).append(cell("S3"));
        return l;
    };

    std::vector<Line> map = {
        horizontalRow("B1", s.barrier1Open, "S1", "I1", "S2", "I2"),
        verticalRow(), verticalRow(), verticalRow(),
        cellRow(),
        verticalRow(), verticalRow(), verticalRow(),
        horizontalRow("B2", s.barrier2Open, "S6", "I4", "S4", "I3"),
    };

    // --- Build the whole screen as one string (no flicker) ---
    std::ostringstream out;
    auto line = [&](const std::string& t) { out << t << "\033[K\n"; };
    int cols = terminalColumns();

    if (firstFrame) {
        out << "\033[?25l\033[2J"; // hide the cursor, clear the screen
        firstFrame = false;
    }
    out << "\033[H";

    // Header
    line(std::string(BOLD) + " TRAFFIC DIGITAL TWIN" + RESET + DIM + "  -  hardware-in-the-loop traffic simulation" + RESET);
    {
        Line l;
        l.add(" Mode: ");
        if (s.mode == SimulationMode::Normal)
            l.add("NORMAL", "\033[1;32m").add(" (2 vehicles, opposite sides, road closures on)");
        else
            l.add("RUSH HOUR", "\033[1;31m").add(" (3 vehicles, no road closures)");
        char speed[16];
        std::snprintf(speed, sizeof(speed), "x%.1f", s.speed);
        l.add("   Speed: ").add(speed, BOLD).add("   ");
        if (s.paused) l.add(" PAUSED ", "\033[43;30m");
        else l.add("RUNNING", GREEN);
        line(l.text);
    }
    {
        Line l;
        l.add(" Arduino: ");
        if (s.arduinoConnected) l.add("CONNECTED", GREEN).add(" (" + s.port + ")");
        else l.add("OFFLINE", YELLOW).add(" (" + s.port + " not found, simulation only)");
        l.add("   Waiting: " + std::to_string(s.vehiclesWaiting));
        l.add("   Completed: " + std::to_string(s.vehiclesCompleted));
        line(l.text);
    }
    line("");

    // Map (left) + recent events (right). Long events wrap onto the next
    // line; the newest events are kept when there isn't room for all of them.
    // Two framed panels side by side: the diorama and the recent events
    const int MAP_INNER = 44;                    // inside width of the diorama frame
    const int COL_EVENTS = MAP_INNER + 4;        // events frame starts here
    const int EVENTS_INNER = std::max(28, cols - COL_EVENTS - 4);
    const int EVENT_WIDTH = EVENTS_INNER - 1;
    const std::string INDENT(10, ' '); // aligns wrapped text after "HH:MM:SS  "
    std::vector<std::pair<std::string, bool>> eventLines; // (text, newest event?)
    for (size_t k = 0; k < events.size(); ++k) {
        std::string e = events[k];
        bool newest = (k == events.size() - 1);
        bool first = true;
        while (!e.empty()) {
            int room = first ? EVENT_WIDTH : EVENT_WIDTH - static_cast<int>(INDENT.size());
            std::string part = e.substr(0, room);
            if (static_cast<int>(e.size()) > room) {
                auto cut = part.find_last_of(' ');
                if (cut != std::string::npos && cut > static_cast<size_t>(room / 2)) part = part.substr(0, cut);
            }
            e = e.substr(part.size());
            while (!e.empty() && e[0] == ' ') e.erase(0, 1);
            eventLines.push_back({(first ? "" : INDENT) + part, newest});
            first = false;
        }
    }
    // Lights + closed roads, shown inside the diorama frame under the map
    {
        Line l;
        l.add(" Lights: I1 ").add(s.lightI1Green ? "GREEN" : "RED", s.lightI1Green ? GREEN : RED);
        l.add("  I4 ").add(s.lightI4Green ? "GREEN" : "RED", s.lightI4Green ? GREEN : RED);
        l.add("   Closed: ");
        if (s.closedStreets.empty()) l.add("none", DIM);
        for (size_t k = 0; k < s.closedStreets.size(); ++k)
            l.add((k ? ", " : "") + s.closedStreets[k], RED);
        map.push_back(Line());
        map.push_back(l);
    }

    const size_t eventRows = map.size(); // event lines shown beside the map
    if (eventLines.size() > eventRows)
        eventLines.erase(eventLines.begin(), eventLines.end() - eventRows);

    auto repeat = [](const std::string& ch, int n) {
        std::string r;
        for (int k = 0; k < n; ++k) r += ch;
        return r;
    };
    // Top border with a title: "┌─ TITLE ──────┐"
    auto top = [&](Line& l, const std::string& title, const std::string& note, int inner) {
        l.add("┌─ ", DIM).add(title, BOLD);
        int used = 2 + static_cast<int>(title.size());
        if (!note.empty()) { l.add(" " + note, DIM); used += 1 + static_cast<int>(note.size()); }
        l.add(" " + repeat("─", std::max(0, inner - used - 1)) + "┐", DIM);
    };
    auto bottom = [&](Line& l, int inner) {
        l.add("└" + repeat("─", inner) + "┘", DIM);
    };

    {
        Line l;
        l.spaces(1);
        top(l, "DIORAMA", "", MAP_INNER);
        l.spaces(1);
        top(l, "RECENT EVENTS", "(full log: traffic_log.txt)", EVENTS_INNER);
        line(l.text);
    }
    for (size_t r = 0; r < map.size(); ++r) {
        Line l;
        l.spaces(1).add("│", DIM);
        l.append(map[r]).to(MAP_INNER + 2).add("│", DIM);
        l.spaces(1).add("│", DIM).add(" ");
        if (r < eventLines.size())
            l.add(eventLines[r].first, eventLines[r].second ? BOLD : nullptr);
        l.to(COL_EVENTS + EVENTS_INNER + 1).add("│", DIM);
        line(l.text);
    }
    {
        Line l;
        l.spaces(1);
        bottom(l, MAP_INNER);
        l.spaces(1);
        bottom(l, EVENTS_INNER);
        line(l.text);
    }
    line("");

    // Vehicles table
    line(std::string(BOLD) + " VEHICLES" + RESET);
    {
        Line l;
        l.add("  Tag  ID", DIM).to(19).add("Type", DIM).to(31).add("Street", DIM).to(40);
        l.add("Progress", DIM).to(59).add("Next", DIM).to(65).add("Exit", DIM).to(71);
        l.add("Status", DIM);
        line(l.text);
    }
    for (size_t k = 0; k < 3; ++k) {
        if (k >= s.vehicles.size()) {
            line(k == 0 && s.vehicles.empty() ? std::string(DIM) + "  (no vehicles on the map right now)" + RESET : "");
            continue;
        }
        const auto& v = s.vehicles[k];
        Line l;
        l.add("  [").add(std::string(1, v.tag), tagColor(v.tag)).add("]  ");
        l.add(v.id, tagColor(v.tag)).to(19);
        l.add(v.type).to(31);
        l.add(v.street).to(40);
        int filled = std::min(10, std::max(0, v.progress / 10));
        l.add("[").add(std::string(filled, '#'), tagColor(v.tag)).add(std::string(10 - filled, '-'), DIM).add("]");
        char pct[8];
        std::snprintf(pct, sizeof(pct), " %3d%%", v.progress);
        l.add(pct).to(59);
        l.add(v.next).to(65);
        l.add(v.exit).to(71);
        if (!v.waitingAt.empty()) l.add("red light at " + v.waitingAt, RED);
        else l.add("moving", GREEN);
        line(l.text);
    }
    line("");

    // Controls
    {
        Line l;
        l.add(" [m]", BOLD).add(" mode  ");
        l.add("[1-6]", BOLD);
        if (s.mode == SimulationMode::Normal) l.add(" close/open road  ");
        else l.add(" (no closures in Rush Hour)  ", DIM);
        l.add("[+/-]", BOLD).add(" speed  ");
        l.add("[p]", BOLD).add(" pause  ");
        l.add("[q]", BOLD).add(" quit");
        line(l.text);
    }
    out << "\033[J";

    std::cout << out.str() << std::flush;
}
