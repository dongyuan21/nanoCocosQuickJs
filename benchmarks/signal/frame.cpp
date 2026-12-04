#include "Game.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
    cqj::Game game;
    if (!game.load(bytes.data(),bytes.size())) { std::cerr<<game.lastError()<<'\n'; return 1; }
    uint32_t hash = 2166136261u;
    int frame = 0;
    std::vector<double> times;
    for (int batch = -3; batch < 41; ++batch) {
        const auto start = std::chrono::steady_clock::now();
        for (int i=0; i<80; ++i, ++frame) {
            if (frame%53==45 && !game.pointer(75,40,true)) return 1;
            if (frame%53==46 && !game.pointer(75,40,false)) return 1;
            if (!game.frame(1./60)) { std::cerr<<game.lastError()<<'\n'; return 1; }
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        if (batch>=0) times.push_back(std::chrono::duration<double,std::micro>(elapsed).count()/80);
        for (auto pixel : game.pixels()) hash = (hash ^ pixel) * 16777619u;
    }
    std::sort(times.begin(),times.end());
    std::cout<<"checksum="<<hash<<" batch_us_per_frame_p50="<<times[20]
             <<" p95="<<times[38]<<"\n";
}
