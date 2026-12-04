#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cqj {
struct Sprite { int width, height; std::vector<uint32_t> rgba; };
using Sprites = std::unordered_map<std::string,Sprite>;
bool decodeSprites(const uint8_t *bytes, size_t size, Sprites &out);
}
