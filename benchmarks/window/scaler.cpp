#include "../../native/player/WindowScaler.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using Pixels = std::vector<uint32_t>;

// The pre-optimization Android present loop. Leave the integer divisions in
// the inner loop so its output and timing stay comparable to the original.
static void reference(uint32_t *dest, int w, int h, int stride,
                      const uint32_t *source, int sw, int sh) {
    const auto v = cqj::fitViewport(w,h,sw,sh);
    for (int y=0; y<h; ++y, dest+=stride) {
        if (y<v.y || y>=v.y+v.h) { std::fill_n(dest,w,0xff000000u); continue; }
        const auto *src=source+size_t((y-v.y)*sh/v.h)*sw;
        std::fill_n(dest,v.x,0xff000000u);
        for (int x=0; x<v.w; ++x) dest[v.x+x]=src[x*sw/v.w];
        std::fill(dest+v.x+v.w,dest+w,0xff000000u);
    }
}

struct Size { int w,h,sw,sh; };

static void compare(cqj::WindowScaler &scaler, Size s, int samples) {
    const int stride = s.w + 7;
    Pixels image(s.sw*s.sh), baseline(stride*s.h,17), output(baseline);
    for (size_t i=0; i<image.size(); ++i) image[i]=uint32_t(i*2654435761u);
    auto oldDraw = [&] { reference(baseline.data(),s.w,s.h,stride,image.data(),s.sw,s.sh); };
    auto newDraw = [&] { scaler.draw(output.data(),s.w,s.h,stride,image.data(),s.sw,s.sh); };
    std::vector<double> oldMs,newMs;
    auto time = [](auto &draw) {
        const auto begin=std::chrono::steady_clock::now();
        draw();
        return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    };
    for (int i=0; i<samples+8; ++i) {
        image[image.size()/2] ^= uint32_t(i+1);
        double a,b;
        if (i%2) { a=time(oldDraw); b=time(newDraw); }
        else { b=time(newDraw); a=time(oldDraw); }
        if (baseline!=output) { std::cerr<<"Pixel or stride mismatch\n"; std::exit(1); }
        if (i>=8) { oldMs.push_back(a); newMs.push_back(b); }
    }
    if (samples) {
        std::sort(oldMs.begin(),oldMs.end());
        std::sort(newMs.begin(),newMs.end());
        std::cout<<s.sw<<"x"<<s.sh<<" -> "<<s.w<<"x"<<s.h
                 <<" old P50/P95 ms "<<oldMs[(samples-1)/2]<<" / "<<oldMs[(samples*95+99)/100-1]
                 <<" new "<<newMs[(samples-1)/2]<<" / "<<newMs[(samples*95+99)/100-1]<<"\n";
    }
}

int main(int argc, char **argv) {
    const bool measure = argc==2 && std::string(argv[1])=="--bench";
    cqj::WindowScaler scaler;
    for (auto size : {Size{1,1,9,5}, {75,39,128,160}, {99,44,99,44},
                      {55,121,17,43}, {55,121,19,39}, {1,19,1,3}})
        compare(scaler,size,0);
    for (auto size : {Size{320,480,160,120}, {1080,1920,160,120},{1920,1080,128,160}})
        compare(scaler,size,measure ? 120 : 0);
}
