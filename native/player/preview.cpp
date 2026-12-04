#include "Game.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

// Read deterministic frame and pointer events from stdin and save the last frame.
int main(int argc, char **argv) {
    if (argc != 3) { std::cerr << "usage: cqj-preview game.cqj frame.ppm\n"; return 2; }
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<uint8_t> data{std::istreambuf_iterator<char>(input), {}};
    cqj::Game game;
    if (!game.load(data.data(), data.size())) { std::cerr << game.lastError() << '\n'; return 1; }
    bool ok = game.frame(0);
    std::string line;
    while (ok && std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string kind;
        double a, b;
        int down;
        in >> kind;
        if (kind == "frame" && (in >> a)) ok = game.frame(a);
        else if (kind == "pointer" && (in >> a >> b >> down)) ok = game.pointer(a,b,down != 0);
        else { std::cerr << "invalid event: " << line << '\n'; return 2; }
    }
    if (!ok) { std::cerr << game.lastError() << '\n'; return 1; }
    std::ofstream out(argv[2], std::ios::binary);
    out << "P6\n" << game.width() << ' ' << game.height() << "\n255\n";
    for (uint32_t pixel : game.pixels()) {
        out.put(pixel & 255); out.put((pixel >> 8) & 255); out.put((pixel >> 16) & 255);
    }
    out.close();
    return out.fail();
}
