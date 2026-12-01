#include "Engine/Game/Input/pad_output.h"
#include <cstdlib>
#include <iostream>
using namespace dingosdk::input;
namespace {unsigned checks{};void check(bool v,const char* why){++checks;if(!v){std::cerr<<why<<'\n';std::exit(1);}}}
int main(){
    PadOutputs outputs;const PadOutput held{0x4000};
    check(outputs.write("first",0,held,100).empty(),"ordinary output remains available");
    check(!outputs.reserve("second",0,150).first,"program cannot replace another live output owner");
    const auto first=outputs.reserve("first",0,150).first;
    check(first && outputs.owns("first",0,first) && !outputs.read(0,150,true),"reservation withdraws the owner's old packet without fabricating a replacement");
    check(!outputs.write("first",0,held,151).empty() && !outputs.write("second",0,held,151).empty(),
        "a reserved program cannot compete with another output stream, including its own plugin");
    check(!outputs.reserve("second",0,152).first && outputs.reserve("first",0,152).first==first,
        "reservation ownership is exclusive and idempotent");
    outputs.release_reservation("second",0,first);outputs.release_reservation("first",0,first+1);
    check(outputs.owns("first",0,first),"foreign and stale cleanup cannot release the current program");
    outputs.release_reservation("first",0,first);
    const auto next=outputs.reserve("second",0,153).first;
    outputs.release_reservation("first",0,first);
    check(next>first && outputs.owns("second",0,next),"new session has a different identity and survives old cleanup");
    outputs.read(0,154,false);
    check(!outputs.owns("second",0,next) && !outputs.read(0,155,true),"focus/menu capture revokes reservations without replaying old packets");
    const auto restored=outputs.reserve("second",0,160).first;
    outputs.release("first");check(outputs.owns("second",0,restored),"unrelated plugin unload leaves owner intact");
    outputs.release("second");
    check(!outputs.owns("second",0,restored) && outputs.write("first",0,held,170).empty(),"owner unload restores ordinary controller output");
    check(!outputs.reserve("second",0,269).first && outputs.reserve("second",0,270).first,
        "existing output expiry boundary is unchanged");
    check(!outputs.reserve("",0,300).first && !outputs.reserve("first",5,300).first,
        "invalid owner or controller never reserves a slot");
    const auto other=outputs.reserve("first",1,300).first;
    check(other && outputs.owns("first",1,other),"different real controller has independent ownership");
    std::cout<<checks<<" controller reservation checks passed\n";
}
