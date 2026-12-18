#pragma once
// Shellfish motion and the attack window in the supplied Wii USA revision 2.
namespace wii_clamp {

struct Site {
    unsigned short key, x, y;
    unsigned char flags, zone;
    constexpr float origin() const { return x + 8.f; }
    constexpr float base() const { return -16.f - y; }
    constexpr bool falls() const { return (flags & 0x10u) != 0; }
    constexpr bool coins() const { return (flags & 15u) == 2; }
};
// The 301 shell poses span X [-38.14, 37.82] and Y [-2.9, 85].
// Allow for the projection of the curved lid before its origin is visible.
constexpr unsigned modelRows = 6;
constexpr unsigned prizesPerShell = 2;
struct View {
    static constexpr unsigned shellPadding = 48, prizePadding = 16;
    float left, right, bottom, top;
    constexpr bool near(float x, float padding) const {
        return x >= left - padding && x <= right + padding;
    }
    constexpr bool shows(float x, float y) const {
        return near(x, shellPadding) && y >= bottom - 96 && y <= top + 12;
    }
};
struct Mesh {
    const char* name;
    const char* file;
    unsigned bytes, count;
};
struct Pose {
    short bone[5][12];
    short tongueX, tongueY;
};

struct Cycle {
    enum Phase : unsigned char { Dormant, Sinking, Shut, Opening, Showing, Signal, Closing, Gone };
    Phase phase;
    unsigned age;
    float y, fallSpeed;

    void start(const Site& site) {
        y = site.base();
        fallSpeed = 0;
        enter(site.falls() ? Sinking : Showing);
    }
    void enter(Phase next) { phase = next; age = 0; }
    void tick() {
        ++age;
        switch(phase) {
        case Sinking:
            fallSpeed += 1.f / 32;
            if(fallSpeed > 2.f / 3)fallSpeed = 2.f / 3;
            y -= fallSpeed;
            break;
        case Shut:    if(age == 16)enter(Opening); break;
        case Opening: if(age == 105)enter(Showing); break;
        case Showing: if(age == 16)enter(Signal); break;
        case Signal:  if(age == 150)enter(Closing); break;
        case Closing: if(age == 46)enter(Shut); break;
        default: break;
        }
    }
    unsigned frame() const {
        switch(phase) {
        case Opening: return age;
        case Signal:  return 105 + age;
        case Showing: return 105;
        case Closing: return 255 + age;
        default:      return 300;
        }
    }
    // Wii reactivates the contents late in open and takes them away nine
    // frames into close. Keep the same windows through consecutive cycles.
    bool accessible() const {
        return phase == Showing || phase == Signal ||
               (phase == Opening && age >= 74) ||
               (phase == Closing && age < 9);
    }
    bool wide() const {
        return phase == Showing || phase == Signal ||
               (phase == Opening && age >= 65) ||
               (phase == Closing && age < 10);
    }
    bool closingOn(float dx, float bottom) const {
        return phase == Closing && age >= 6 && age <= 10 &&
               dx > -32.f && dx < 32.f && bottom >= y + 12.f && bottom < y + 46.f;
    }
};
} // namespace wii_clamp
