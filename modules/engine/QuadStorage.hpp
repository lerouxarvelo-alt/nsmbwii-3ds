#pragma once
#include "sys/Allocator.h"
#include "sead/heap/seadExpHeap.h"

// USA Gold's SimpleRenderer destructor does not release its two vertex
// streams or its index array. Native clients rely on an enclosing heap
// being destroyed. A mod calling initialize() with the current heap can
// otherwise leave 63,744 bytes on SystemHeap per 192-quad renderer.
// Give those private buffers one owner. Release after the last GPU fence.
struct QuadStorage {
    sead::Heap* heap;
    static constexpr unsigned bytes(unsigned quads,unsigned extra=0){
        // Four 40-byte vertices, double-buffered, plus six u16 indices.
        // Include the child heap, block headers and up to 128-byte alignment.
        return (quads*(2*4*40+6*2)+extra+1024+127)&~127u;
    }
    sead::Heap* open(unsigned quads,unsigned extra=0){
        if(heap||!SystemHeap||!quads||quads>4096||extra>1024*1024)return nullptr;
        const auto n=bytes(quads,extra);
        if(SystemHeap->getMaxAllocatableSize(128)<n)return nullptr;
        heap=sead::ExpHeap::tryCreate(n,"MapQuads",SystemHeap);
        return heap;
    }
    void release(){
        if(!heap)return;
        auto* old=heap;
        heap=nullptr;
        old->destroy();
    }
};
