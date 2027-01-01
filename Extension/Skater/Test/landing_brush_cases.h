#pragma once
#include "Extension/Skater/landing_brush.h"
#include "Extension/Skater/transfer_guide.h"
// What a clean guided landing leaves out of the body's contacts.
template<class Check> void landing_brush_cases(Check check) {
    namespace l=dingosdk::landing_brush;
    namespace b=dingosdk::skater_body;
    const auto bit=[](b::Bone bone){return 1u<<b::index(bone);};
    const auto at=[](l::Touches& t,b::Bone bone)->l::Touch&{return t[b::index(bone)];};
    l::Touches t{};
    check(l::brushed(t)==0,"no touch, nothing left out");
    // AC437, sequence 325: a Madonna's head on the floor, 97 ms after touchdown.
    at(t,b::Bone::neck1)={4.22f,0,true,false,false};
    check(l::brushed(t)==bit(b::Bone::neck1),"the head on the ground is left out");
    // Sequence 14: a Benihana's right arm.
    t={};
    at(t,b::Bone::right_hand)={6.34f,0,true,false,false};
    at(t,b::Bone::right_forearm)={8.02f,0,true,false,false};
    at(t,b::Bone::right_arm)={0,10.29f,true,false,false};
    const auto arm=bit(b::Bone::right_hand)|bit(b::Bone::right_forearm)|bit(b::Bone::right_arm);
    check(l::brushed(t)==arm,"and so is the whole arm, near a tracked point too");
    check(l::groups({-1,-1,-1,static_cast<int>(b::index(b::Bone::right_arm)),-1,-1,-1,-1},arm)==8u,"its group goes with it");
    // What the game must still hear.
    for(const auto foot:{b::Bone::left_toe,b::Bone::left_foot,b::Bone::right_toe,b::Bone::right_foot}) {
        t={};at(t,foot)={3,0,true,false,false};
        check(l::brushed(t)==0,"a foot's touch stays");
    }
    t={};at(t,b::Bone::board_root)={3,0,true,false,false};
    check(l::brushed(t)==0,"the board's own stays");
    t={};at(t,b::Bone::right_leg)={3,0,true,true,false};
    check(l::brushed(t)==0,"a part on the board stays");
    t={};at(t,b::Bone::hips)={9,0,true,false,true};
    check(l::brushed(t)==0,"a car is no ground");
    t={};at(t,b::Bone::hips)={9,0,false,false,false};
    check(l::brushed(t)==0,"nor is something unknown");
    t={};at(t,b::Bone::hips)={NAN,0,true,false,false};
    check(l::brushed(t)==0,"an unreadable hit is none");
    check(l::groups({0,-1,24,99,static_cast<int>(b::index(b::Bone::right_toe)),-1,-1,-1},~0u>>8)==16u && l::groups({0,-1,24,99,-1,-1,-1,-1},~0u)==0,
        "a group with no bone, or one that does not exist, stays");
    check(l::plausible({0,0},{0,0,0,0,0}) && l::plausible({0,17.9f},{1,0,0,1,1}),"what the game writes is believed");
    check(!l::plausible({-1,0},{}) && !l::plausible({0,NAN},{}) && !l::plausible({INFINITY,0},{}) && !l::plausible({3e9f,0},{}) &&
        !l::plausible({0,0},{0,0,0,0x3f,0}),"a record of anything else is not");
    check(l::plausible({-1,-1,0,23,-1,-1,-1,-1}) && !l::plausible({-1,-1,24,-1,-1,-1,-1,-1}) && !l::plausible({-2,-1,-1,-1,-1,-1,-1,-1}),
        "nor is a group of a bone that does not exist");
    check(l::riding(100) && l::riding(101) && l::riding(201) && !l::riding(300) && !l::riding(504) && !l::riding(400) && !l::riding(103),
        "only while he rides");
    // The shield says what is clean.
    namespace g=dingosdk::transfer_guide;
    g::Step step;step.time=.05f;step.verdict=0;
    check(g::braced(step,false,false) && !g::braced(step,true,false) && !g::braced(step,false,true),"an unfinished flip or a held grab has no shield");
    step.bad=true;
    check(!g::braced(step,false,false),"nor has a crooked board");
}
