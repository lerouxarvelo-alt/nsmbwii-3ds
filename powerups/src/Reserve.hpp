#pragma once
#include "SuitCore.hpp"

// Keep all native inventory IDs legal. One native Flower can represent
// exactly one custom item, with its identity carried for the play session.
namespace reserve {
using outfit::Form;
constexpr unsigned Empty=9,Flower=1;
struct Gift {
    unsigned id;
    Form form;
};
inline Gift outgoing(unsigned power,Form form) {
    switch(power) {
    case 2:return {Flower,form};     // Fire, Ice, Penguin or Propeller
    case 4:return {6,outfit::Plain}; // Super Leaf
    case 6:return {7,outfit::Plain}; // Gold Flower
    default:return {Empty,outfit::Plain};
    }
}
struct Ticket {int actor;Form form;};
struct Box {
    Form stored,departing;
    unsigned exitTicks;
    Ticket falling[4];
    bool writing,receiving;
    void replace(Form f) {stored=f;departing=outfit::Plain;exitTicks=0;}
    Form display() const {return exitTicks?departing:stored;}
    void tick() {if(exitTicks && !--exitTicks)departing=outfit::Plain;}
    void sync(unsigned native) {if(native!=Flower)stored=outfit::Plain;}
    Form find(int actor) const {
        for(auto& t:falling)if(t.form!=outfit::Plain && t.actor==actor)return t.form;
        return outfit::Plain;
    }
    void forget(int actor) {
        for(auto& t:falling)if(t.actor==actor)t={};
    }
    bool flying() const {
        for(auto& t:falling)if(t.form!=outfit::Plain)return true;
        return false;
    }
    void release(int actor) {
        if(stored==outfit::Plain)return;
        forget(actor);
        for(auto& t:falling)if(t.form==outfit::Plain) {
            t={actor,stored};
            break;
        }
        // The native slot takes a few frames to shrink out after the tap.
        // Keep its old graphic during that animation only.
        departing=stored;exitTicks=32;
        stored=outfit::Plain;
    }
    void finishRoom() {
        for(auto& t:falling)t={};
        replace(stored);
        receiving=writing=false;
    }
};
}
