#pragma once
struct Record {
    u8 world,node,active,reserved;
    u8 flags[9][48]; // 1 clear, 2 alternate, 4..16 Star Coins
    u8 stock[12];
    u8 costume,item,ordinary,extra;
    u32 score;
    u16 lives;
    u8 coins,pad;
    u8 events[64]; // last node per world 1..9, red switch 10, map state 11..63
    u16 best[9][48];
    u8 misses[9][48];
};
struct Journal {
    u32 magic,format,seq,noItems;
    Record slots[3];
    u32 crc;
};
static const u32 magic=0x57425232,revision=2;
static u32 digest(const u8* p,unsigned length) {
    u32 c=~0u;
    for(unsigned i=0;i<length;++i) {
        c^=p[i];
        for(int k=0;k<8;++k)c=(c>>1)^((c&1)?0xedb88320u:0);
    }
    return ~c;
}
static u32 checksum(const Journal& j){return digest((const u8*)&j,sizeof(Journal)-4);}
static_assert(sizeof(Record)==1820&&sizeof(Journal)==5480,"Wii save layout changed");
static bool valid(const Journal& j){
    if(j.magic!=magic||j.format!=revision||!j.seq||j.crc!=checksum(j)||(j.noItems&~3u))return false;
    for(const auto& r:j.slots){
        if(r.active>1||r.world>9||r.node>=48||r.costume>3||r.item>3||
           r.ordinary>7||r.extra>9||r.lives>1110||r.coins>99)return false;
        if(r.active&&!r.world)return false;
    }
    return true;
}
// A valid pair of 1,592-byte development banks may be upgraded in place.
// Install bank 1 of the larger format first so both originals survive a
// torn write. Missing per-course scores and death counts start at zero.
static bool importV1(Journal& dst,const u8* src,unsigned n){
    if(n<1592)return false;
    auto* raw=(const u32*)src;
    if(raw[0]!=magic||raw[1]!=1||!raw[2]||digest(src,1588)!=raw[397])return false;
    dst.magic=magic;dst.format=revision;dst.noItems=raw[3];dst.seq=raw[2];
    for(int i=0;i<3;++i) {
        auto* p=(u8*)&dst.slots[i];
        for(unsigned j=0;j<sizeof(Record);++j)p[j]=j<524?src[16+i*524+j]:0;
    }
    dst.crc=checksum(dst);
    return valid(dst);
}
static bool later(const Journal& a,const Journal& b){return !b.seq||int(a.seq-b.seq)>0;}
static void copySlot(Record& destination,const Record& source){
    // A byte copy also includes reserved fields used by optional game modules.
    u8* out=(u8*)&destination;
    const u8* in=(const u8*)&source;
    for(unsigned i=0;i<sizeof(Record);++i)out[i]=in[i];
}
static void clearSlot(Record& slot){
    auto* dst=(u8*)&slot;
    for(unsigned i=0;i<sizeof(Record);++i)dst[i]=0;
}
