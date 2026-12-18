#pragma once
// Values from the cloud block and coin Lakitu routines in Wii USA revision 2.
namespace wii_cloud {
struct Block {
    unsigned short x, y;
    unsigned char settings, zone;
    constexpr unsigned lifetime() const { return (settings >> 4) * 600u; }
    constexpr unsigned height() const { return settings & 15; }
    constexpr unsigned nativeSettings() const {
        // Gold keeps the height at bit 20 and reads the timer at bit 16.
        return (height() << 20) | ((settings >> 4) << 16);
    }
    constexpr float centerX() const { return x + 8.f; }
    constexpr float bottom() const { return -16.f - y; }
    constexpr float centerY() const { return bottom() + 12.f; }
};
struct Mesh {
    const char *name, *path;
    unsigned bytes, count;
};
struct Trigger {
    enum Phase : unsigned char { Ready, Struck, Opening, Spent };
    Phase phase;
    unsigned char age;
    void hit() {
        if(phase == Ready)phase = Struck;
    }
    bool request() const { return phase == Struck; }
    void start(bool created) {
        phase = created ? Opening : Ready;
        age = 0;
    }
    void step() {
        if(phase == Opening && ++age >= 4)phase = Spent;
    }
    float scale() const { return 1.5f - age * .05f; }
};
} // namespace wii_cloud
