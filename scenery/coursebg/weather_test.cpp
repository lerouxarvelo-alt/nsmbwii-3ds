// Host tests for the environment mapping. The ARM call is excluded here.
#define WIIBG_HOST_TEST
#include "Weather.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

int main() {
    using namespace wii_weather;
    assert(nativeName(nullptr) == nullptr);
    for (const char* key : {"", "Nohara", "W", "World", "WGrassX", "wgrass",
                            "WCoral2", "Setsugen", "WFirePeak", "Kazan_soto"}) {
        assert(nativeName(key) == key);
    }
    for (const auto& view : views) {
        assert(std::strcmp(nativeName(view.alias), view.native) == 0);
        assert(nativeName(view.native) == view.native);
        std::string extra = std::string(view.alias) + "_Extra";
        assert(nativeName(extra.c_str()) == extra.c_str());
        std::printf("%s %s\n", view.alias, view.native);
    }
}
