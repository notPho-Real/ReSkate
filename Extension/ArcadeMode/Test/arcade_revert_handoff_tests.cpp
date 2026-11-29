#include "Extension/ArcadeMode/arcade_input_session.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace dingosdk::arcade_mode;
InputAdmission base(){InputAdmission a{};a.gameplay=a.may_start=a.authored=a.action_fresh=a.inspected_stance=a.manual_safe=a.manual_prepare=true;a.pose=SkatePose::riding;a.action_mode=ActionExperiment::classic;
 // This fixture exercises admitted landing Revert ownership. Ordinary ground
 // RT is Switch and cannot supply the old test's implicit Revert prerequisite.
 a.triggers={nullptr,[](void*,const TriggerPress& press,const InputNativeContext&,std::uint64_t) noexcept {
  return press.context==InputContext::ground ?
   TriggerDecision{TriggerOwner::landing_revert,press.press.at+1,true}:TriggerDecision{};
 }};
 return a;}
NativeGesture::Output poll(InputSession& s,InputAdmission& a,std::uint64_t now,PhysicalInputSample p={},unsigned state=0,std::uint64_t owner=1){a.tick=now;a.native_context={true,true,{owner,1,1},now+1,now,false,a.pose==SkatePose::air,1,1};a.native_context.flip={true,-1,1,state?state:a.pose==SkatePose::air?201u:100u,a.pose==SkatePose::air?2u:1u};return s.poll(now,p,0,0,a);}
int main(){
 const std::array catalog{PreparedGesture{1,false,GestureContext::ground,{{0,0,-32767},{18,0,32767},{21,0,0},{24,0,0}}},PreparedGesture{2,false,GestureContext::ground,{{0,0,-32767},{18,28000,28000},{21,0,0},{24,0,0}}}};
 unsigned failures{};
 std::cout<<"family,age_ms,drained_first,admitted,expected\n";
 for(std::uint64_t age:{99u,100u,101u,679u,680u,681u,1000u})for(bool drained:{false,true}){
  InputSession s;auto a=base();a.catalog=catalog;poll(s,a,0);poll(s,a,10,{0,0,0,0,255});
  for(std::uint64_t t=20;t<10+age;t+=10)poll(s,a,t);
  if(drained)poll(s,a,10+age-1);
  const auto press=poll(s,a,10+age,{0x1000});const auto release=poll(s,a,60+age);
  const bool admitted=press.authored_playback && press.requested_id==1 && release.jump.setup_admitted;
  const bool expected=age>=680;
  failures+=admitted!=expected;std::cout<<"ollie,"<<age<<","<<drained<<","<<admitted<<","<<expected<<"\n";
 }
 for(int sign:{-1,1}){
  InputSession s;auto a=base();poll(s,a,0);poll(s,a,10,{0,0,0,0,255});for(std::uint64_t t=20;t<680;t+=10)poll(s,a,t);poll(s,a,680,{0,0,static_cast<std::int16_t>(-sign*25000)});
  const auto same=poll(s,a,690,{0,0,static_cast<std::int16_t>(sign*25000)});const auto next=poll(s,a,691);
  const bool admitted=same.manual.owns && next.manual.owns && same.manual.request==sign && next.manual.request==sign;
  failures+=!admitted;std::cout<<(sign<0?"manual,":"nose-manual,")<<680<<",0,"<<admitted<<",1"<<"\n";
 }
 {
  InputSession s;auto a=base();a.catalog=catalog;poll(s,a,0);poll(s,a,10,{0,0,0,0,255});for(std::uint64_t t=20;t<100;t+=10)poll(s,a,t);poll(s,a,100,{0,-25000});a.pose=SkatePose::air;
  const auto air=poll(s,a,110,{0x4000,-25000});a.pose=SkatePose::riding;const auto landed=poll(s,a,120);
  failures+=!air.authored_playback || landed.authored_playback;std::cout<<"flip-one-air-sample,100,0,"<<air.authored_playback<<",1"<<"\n";
 }
 for(unsigned cadence:{8u,17u,34u}) {
  InputSession left,right;auto l=base(),r=base();poll(left,l,0);poll(right,r,0);
  for(unsigned age=0;age<750;age+=cadence) {
   const auto lt=poll(left,l,10+age,{0,0,0,255,0});
   const auto rt=poll(right,r,10+age,{0,0,0,0,255});
   failures+=lt.action.owned!=rt.action.owned || lt.action.pad.left_x!=rt.action.pad.left_x ||
    lt.action.pad.left_y!=rt.action.pad.left_y || lt.action.pad.right_y!=rt.action.pad.right_y ||
    lt.action.requested!=rt.action.requested || lt.authored_playback || rt.authored_playback;
  }
 }
 // P16: the physical Manual pair arrives before the Revert recipe ends,
 // while native state101 still cannot accept RS balance. The consumed held
 // diagonal must not become another native steering/powerslide command.
 for(unsigned cadence:{8u,17u,34u})for(int sign:{-1,1})for(int lateral:{-21000,21000}) {
  InputSession s;auto a=base();poll(s,a,0);poll(s,a,10,{0,0,0,0,255});
  a.manual_safe=false;
  bool reserved=false;
  for(std::uint64_t t=20;t<900;t+=cadence) {
   const auto vertical=t<500?0:t<580?-sign*24000:t<660?0:sign*24000;
   const PhysicalInputSample p{0,static_cast<std::int16_t>(vertical?lateral:0),static_cast<std::int16_t>(vertical)};
   const auto out=poll(s,a,t,p,101);
   failures+=out.manual.owns || out.right_y || out.authored_playback;
   if(t>=700) {
    reserved=true;
    failures+=!out.action.pad.owns_left_stick || out.action.pad.left_x || out.action.pad.left_y ||
     out.action.pad.owns_right_stick || !out.command_busy || out.automatic_push;
   }
  }
  failures+=!reserved;
  a.manual_safe=true;
  const auto ready=poll(s,a,900,{0,static_cast<std::int16_t>(lateral),static_cast<std::int16_t>(sign*24000)});
  failures+=!ready.manual.owns || ready.manual.request!=sign || ready.right_y!=sign*20000 ||
   !ready.action.pad.owns_left_stick || ready.action.pad.left_x || ready.action.pad.left_y;
  // The same held diagonal remains consumed after native admission, including
  // both Manual identities. Neutral returns LS without releasing RS balance.
  for(std::uint64_t t=900+cadence;t<1050;t+=cadence) {
   const auto held=poll(s,a,t,{0,static_cast<std::int16_t>(lateral),static_cast<std::int16_t>(sign*24000)});
   failures+=!held.manual.owns || !held.action.pad.owns_left_stick ||
    held.action.pad.left_x || held.action.pad.left_y || held.right_y!=sign*20000;
  }
  const auto neutral=poll(s,a,1060);
  const auto steering=poll(s,a,1080,{0,static_cast<std::int16_t>(lateral),static_cast<std::int16_t>(sign*24000)});
  failures+=!neutral.manual.owns || neutral.action.pad.owns_left_stick ||
   !steering.manual.owns || steering.action.pad.owns_left_stick;
 }
 // Release the reservation on changed direction, new commands, bail, OFF,
 // stale data and ownership changes. It cannot rearm from the same held input.
 for(unsigned interruption=0;interruption<12;++interruption) {
  InputSession s;auto a=base();poll(s,a,0);a.manual_safe=false;
  poll(s,a,10,{0,-21000,24000},101);poll(s,a,30,{0,-21000,24000},101);
  poll(s,a,70,{},101);poll(s,a,110,{0,-21000,-24000},101);
  poll(s,a,130,{0,-21000,-24000},101);a.manual_safe=true;
  const auto ready=poll(s,a,150,{0,-21000,-24000});
  failures+=!ready.manual.owns || !ready.action.pad.owns_left_stick;
  PhysicalInputSample p{0,-21000,-24000};unsigned state=100;std::uint64_t owner=1;
  if(interruption==0)p={};
  if(interruption==1)p.x=21000; // Fresh lateral steering with the same vertical intent.
  if(interruption==2)owner=2;
  if(interruption==3)a.gameplay=false;
  if(interruption==4)a.external_owner=true;
  if(interruption==5){a.pose=SkatePose::bail;state=102;}
  if(interruption==6)p.buttons=1;
  if(interruption==7)p.buttons=0x1000;
  if(interruption==8)s.cancel_manual();
  if(interruption==9){a.pose=SkatePose::air;state=201;}
  if(interruption==10)a.action_mode=ActionExperiment::off;
  const auto stopped=interruption==11?s.poll(400,p,0,0,a):poll(s,a,170,p,state,owner);
  failures+=stopped.action.pad.owns_left_stick;
  if(interruption<2) {
   const auto fresh=poll(s,a,190,{0,-21000,-24000});
   failures+=fresh.action.pad.owns_left_stick || !fresh.manual.owns;
  }
 }
 for(unsigned interruption=0;interruption<7;++interruption) {
  InputSession s;auto a=base();poll(s,a,0);a.manual_safe=false;
  poll(s,a,10,{0,-21000,24000},101);poll(s,a,30,{0,-21000,24000},101);
  poll(s,a,70,{},101);poll(s,a,110,{0,-21000,-24000},101);
  const auto held=poll(s,a,130,{0,-21000,-24000},101);
  failures+=!held.action.pad.owns_left_stick || held.action.pad.left_x || held.action.pad.left_y;
  PhysicalInputSample p{0,-21000,-24000};unsigned state=101;std::uint64_t owner=1;
  if(interruption==0)p={}; // Neutral releases the modifier, not the queued selection.
  if(interruption==1)p.y=24000; // A different direction is not this held throw.
  if(interruption==2)owner=2;
  if(interruption==3)a.gameplay=false;
  if(interruption==4)a.external_owner=true;
  if(interruption==5){a.pose=SkatePose::bail;state=102;}
  if(interruption==6)p.buttons=1; // D-pad ownership cannot swallow an independent stick.
  const auto stopped=poll(s,a,150,p,state,owner);
  failures+=stopped.action.pad.owns_left_stick;
 }
 std::cout<<"qualified LT/RT landing parity, failures="<<failures<<"\n";
 return failures?1:0;
}
