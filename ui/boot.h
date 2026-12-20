#pragma once
#include <cstdint>
namespace sentinel {
constexpr uint32_t boot_ms = 4100;
void boot_start();
void boot_frame(uint32_t elapsed);
void brand_icon(int x, int y);
}
