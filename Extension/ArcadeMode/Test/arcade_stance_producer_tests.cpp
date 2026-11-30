// Exercise the actual native adapter with a fake original setter. No game,
// hook installation or synthetic stance transition is involved.
#include "Extension/ArcadeMode/arcade_native_stance.cpp"
#include <cstdlib>
#include <iostream>

namespace fixture {
unsigned checks{},calls{};
bool owner_available=true;
dingosdk::NoBailSkater owner;
std::uintptr_t expected_secondary{},expected_model{};
std::uint8_t cell{},requested{};
void check(bool valid,const char* message) {
    ++checks;if(!valid){std::cerr<<message<<'\n';std::exit(1);}
}
std::uintptr_t original(std::uintptr_t secondary,std::uintptr_t model,std::uint8_t value) {
    ++calls;check(GetLastError()==123,"native caller last-error preserved on entry");
    check(secondary==expected_secondary && model==expected_model,"native arguments preserved");
    requested=cell=value;SetLastError(345);return 0x12345678;
}
}
namespace dingosdk {
bool no_bail_skater(NoBailSkater& value) noexcept {value=fixture::owner;return fixture::owner_available;}
HookStatus WINAPI hook_prepare(void*,void*,void**) {return HookNotInitialized;}
HookStatus WINAPI hook_enable(void*) {return HookNotInitialized;}
HookBatch::HookBatch() noexcept=default;
HookBatch::~HookBatch()=default;
}
namespace dingosdk::supported_build {bool running_image_matches(std::uintptr_t) noexcept{return true;}}
namespace dingosdk::profile_runtime {thread_local std::uintptr_t executing_expression{};}
namespace dingosdk::logging {
bool enabled(Level) noexcept{return false;}
void write(Level,Context,Channel,std::string_view) noexcept{}
void write(Level,Channel,std::string_view) noexcept{}
}
int main() {
    using namespace dingosdk::arcade_mode::native_stance;
    using fixture::check;
    alignas(8) std::array<std::uint8_t,0x700> core{};
    alignas(8) std::array<std::uint8_t,0x100> model{},descriptor{};
    const auto address=[](auto& bytes){return reinterpret_cast<std::uintptr_t>(bytes.data());};
    const auto put=[](auto& bytes,std::size_t at,auto value){std::memcpy(bytes.data()+at,&value,sizeof(value));};
    fixture::owner={0x140000000,0x20000,address(core),0,0};
    put(core,animation::model,address(model));
    fixture::expected_secondary=address(descriptor)+animation::secondary_type;
    fixture::expected_model=address(model)+animation::model_state;
    original_bool_setter=&fixture::original;
    const auto invoke=[&](std::uint8_t value) {
        const auto before=fixture::calls;SetLastError(123);
        const auto result=observe_bool_setter(fixture::expected_secondary,fixture::expected_model,value);
        check(fixture::calls==before+1 && result==0x12345678 && fixture::requested==value && GetLastError()==345,
              "original called exactly once; result, requested byte and native last-error retained");
    };
    invoke(0);check(producer.count==0,"disabled observer forwards without a row");
    producer.owner=fixture::owner;producer.model=address(model);producer.pending=true;
    producer.descriptors[0]=address(descriptor);producer.until=GetTickCount64()+5000;
    invoke(1);
    check(producer.count==1 && producer.rows[0].property==0 && producer.rows[0].requested==1 &&
          producer.rows[0].owner_current && producer.rows[0].before==-1 && producer.rows[0].after==-1,
          "missing model values stay unknown while the real setter receipt is retained");
    producer.descriptors[0]=0;invoke(0);check(producer.count==1,"unselected descriptor is not captured");
    producer.descriptors[0]=address(descriptor);++fixture::expected_model;
    invoke(1);check(producer.count==1,"foreign model is not captured");--fixture::expected_model;
    producer.until=GetTickCount64()-1;invoke(0);check(producer.count==1,"expired observer forwards without a row");
    producer.until=GetTickCount64()+5000;fixture::owner_available=false;
    invoke(1);check(!producer.until.load() && producer.count==1,"owner loss stops observation without suppressing native execution");
    fixture::owner_available=true;producer.until=GetTickCount64()+5000;
    producer.count=producer.rows.size();const auto dropped=producer.dropped.load();
    invoke(0);check(producer.dropped.load()==dropped+1,"full buffer reports loss and still forwards the setter");
    check(!capture_producers(5001),"oversized capture rejected");
    check(capture_producers(0) && !producer.until.load(),"explicit stop closes observation gate");
    producer.drained=producer.count;drain_producers();
    check(!producer.pending && !capture_producers(0),"end drain permits a later capture and rejects an idle stop");
    std::cout<<fixture::checks<<" native producer adapter checks passed\n";
}
