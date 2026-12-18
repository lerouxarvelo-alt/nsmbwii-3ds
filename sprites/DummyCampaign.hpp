#pragma once
namespace campaign {
static volatile unsigned selected;
static unsigned levelKey(){return selected;}
unsigned char pad[0x120] __attribute__((aligned(4)));
static bool connected=true;
static unsigned char* controller(){return connected?pad:nullptr;}
static constexpr unsigned Up=0x110000,Down=0x220000;
template<class T> static T& at(void* p,int d) {
    return *reinterpret_cast<T*>(static_cast<unsigned char*>(p)+d);
}
}
