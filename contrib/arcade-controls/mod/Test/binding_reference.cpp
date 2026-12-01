#include "Extension/ArcadeMode/arcade_trick_table.h"
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace dingosdk::arcade_mode;
std::string key(ArcadeTrick trick) {
    if(trick==ArcadeTrick::none)return "none";
    if(const auto* definition=trick_definition(trick))return std::string(definition->key);
    switch(trick) {
    case ArcadeTrick::boardslide_or_lipslide:return "boardslide_or_lipslide";
    case ArcadeTrick::noseslide_or_tailslide:return "noseslide_or_tailslide";
    case ArcadeTrick::crooked_or_overcrook:return "crooked_or_overcrook";
    case ArcadeTrick::smith_or_feeble:return "smith_or_feeble";
    default:throw std::runtime_error("unmapped semantic identity");
    }
}
int main() {
    constexpr const char* families[]{"flip","grab","grind"};
    constexpr const char* directions[]{"none","left","up","right","down","up_left","up_right","down_left","down_right","invalid"};
    constexpr const char* relationships[]{"unknown","parallel","perpendicular"};
    std::cout<<"{\"named\":[";
    bool first=true;
    for(unsigned f=0;f<3;++f)for(unsigned d=0;d<10;++d)for(unsigned p=0;p<5;++p) {
        if(!first)std::cout<<",";first=false;
        std::cout<<"["<<std::quoted(families[f])<<","<<std::quoted(directions[d])<<","<<p<<","
            <<std::quoted(key(select_named_trick(static_cast<TrickFamily>(f),static_cast<TrickDirection>(d),p)))<<"]";
    }
    std::cout<<"],\"grind\":[";first=true;
    for(unsigned d=0;d<10;++d)for(unsigned p=0;p<5;++p)for(unsigned n=0;n<4;++n)for(unsigned r=0;r<3;++r) {
        if(!first)std::cout<<",";first=false;
        std::cout<<"["<<std::quoted(directions[d])<<","<<p<<","<<n<<","<<std::quoted(relationships[r])<<","
            <<std::quoted(key(select_grind(static_cast<TrickDirection>(d),p,n,static_cast<RailRelationship>(r))))<<"]";
    }
    std::cout<<"]\n}";
}
