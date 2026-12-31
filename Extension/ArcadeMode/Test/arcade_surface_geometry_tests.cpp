#include "Extension/ArcadeMode/arcade_surface_geometry_native.h"
#include "Engine/Game/World/physics_component_owner.h"
#include "Extension/World/local_surface_clearance.h"
#include "Extension/World/surface_patch.h"
#include "Engine/Game/World/physics_query_context.h"
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <map>
#include <vector>

using namespace dingosdk;
using namespace dingosdk::arcade_mode;
namespace dingosdk { bool surface_geometry_test_read(std::uintptr_t,void*,std::size_t) noexcept; }
namespace {
unsigned checks{};
void check(bool value, const char* message) {
    ++checks;
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}
void physics_query_context_checks() {
    namespace e=game::build::v20260929::engine;
    namespace r=game::build::v20260929::rigid_bodies;
    namespace q=game::build::v20260929::park_editor;
    constexpr std::uintptr_t base=0x140000000,client=0x100000,context=0x200000,
        world=0x300000,tls_table=0x400000,tls=0x500000;
    std::map<std::uintptr_t,std::vector<unsigned char>> memory;
    const auto put=[&]<class T>(std::uintptr_t address,T value) {
        auto& bytes=memory[address];bytes.resize(sizeof(T));std::memcpy(bytes.data(),&value,sizeof(T));
    };
    put(client,base+e::client_vtable);put(client+r::client_context,context);
    put(client+r::client_phase,std::uint32_t{13});put(base+e::tls_index,std::uint32_t{2});
    put(tls_table+2*sizeof(std::uintptr_t),tls);put(tls+r::tls_active,std::uint8_t{1});
    put(tls+r::tls_context,context);put(world+q::query_readers,q::query_reader_limit);
    put(world+q::query_secondary_readers,q::query_reader_limit);
    const auto baseline=memory;
    unsigned reads{},change_at{};
    const auto read=[&]<class T>(std::uintptr_t address,T& value) {
        if(++reads==change_at)put(tls+r::tls_context,context+0x10000);
        const auto it=memory.find(address);
        if(it==memory.end()||it->second.size()!=sizeof(T))return false;
        std::memcpy(&value,it->second.data(),sizeof(T));return true;
    };
    const auto valid=[&] {return physics_query_context::current(base,client,tls_table,context,world,read);};
    check(valid(),"current physics worker qualifies without customization-thread affinity");
    for(const auto& [address,bytes]:baseline) {
        (void)bytes;memory=baseline;memory.erase(address);
        check(!valid(),"every worker context and query lock observation must be readable");
    }
    memory=baseline;put(client+r::client_phase,std::uint32_t{21});
    check(valid(),"both supported native physics phases qualify");
    for(auto phase:{0u,12u,14u,20u,22u}) {
        memory=baseline;put(client+r::client_phase,phase);
        check(!valid(),"other native phases cannot query from collision callback");
    }
    for(auto offset:{q::query_readers,q::query_secondary_readers}) {
        for(auto value:{0u,q::query_reader_limit+1,UINT32_MAX}) {
            memory=baseline;put(world+offset,value);
            check(!valid(),"writer-owned query world rejects before native call");
        }
        memory=baseline;put(world+offset,std::uint32_t{1});
        check(valid(),"last native reader slot is valid");
    }
    memory=baseline;put(tls+r::tls_active,std::uint8_t{0});check(!valid(),"inactive worker rejected");
    memory=baseline;put(tls+r::tls_context,context+1);check(!valid(),"foreign worker realm rejected");
    memory=baseline;put(client+r::client_context,context+1);check(!valid(),"changed client context rejected");
    memory=baseline;put(client,base+e::client_vtable+1);check(!valid(),"wrong client type rejected");
    memory=baseline;put(base+e::tls_index,std::uint32_t{4096});check(!valid(),"invalid TLS index rejected");
    memory=baseline;put(tls_table+2*sizeof(std::uintptr_t),std::uintptr_t{0});check(!valid(),"missing TLS block rejected");
    for(unsigned at=1;at<=16;++at) {
        memory=baseline;reads=0;change_at=at;
        check(!valid(),"context changes during observation fail closed");
    }
    change_at=0;memory=baseline;
    constexpr auto next_tls=tls+0x10000;
    put(tls_table+2*sizeof(std::uintptr_t),next_tls);put(next_tls+r::tls_active,std::uint8_t{1});
    put(next_tls+r::tls_context,context);
    check(valid(),"new worker TLS can qualify the same current world on a later callback");
}
struct Fixture {
    static inline Fixture* running{};
    SurfaceGeometryContext live{{1,2,3,4,5},{true,true,{1,2,3},1,1000,false,false,1,1},6,7,1,90,1,SurfaceGeometryPhase::park};
    std::uint64_t time{1000};
    unsigned calls{}, pops{}, frees{}, entities{}, first{3}, delay{}, clock_step{}, vertical_delay{}, vertical_calls{};
    unsigned clearance_delay_us{}, query_remainder_us{};
    float sx{}, sz{};
    bool spine_scene{};
    float scene_hip{},scene_drop{},scene_yaw{},scene_gap{.3f};
    SurfaceGeometryVector scene_origin{};
    bool scene_blocked{};
    float curve_radius{},curve_yaw{};
    SurfaceGeometryVector curve_origin{},curve_normal{};
    bool roof{}, unknown{}, seam{}, fold{}, edge{}, miss{}, bad_fraction{}, bad_data{}, wrong_world{}, overflow{},
        bad_body{}, changed_owner{}, changed_context{}, throw_query{}, no_context{}, many_self{}, self{}, read_fail{},
        throw_pop{}, throw_free{};
    std::uint32_t generation{9};
    std::array<float,8> fractions{};
    std::array<std::uintptr_t,5> data{};
    std::array<std::array<float,4>,8> hit_positions{},hit_normals{};
    bool contact_ready{true},missing_normal{},bad_normal{},reversed_normal{},bad_position{};
    std::array<std::uintptr_t,2> table{};
    std::uintptr_t allocator{};
    float last_x{};
    bool self_hit{};
    bool native_self{}, foreign_component{}, changing_component{};
    unsigned self_vector_fault{},vector_reads{};
    bool zero_fraction{};SurfaceGeometryVector self_position_offset{};
    unsigned component_calls{}, reject_component_at{};
    bool wall{}, upper_gap{}, lower_gap{},contact_scene{};
    bool partitioned_wall{}, partitioned_ground{};
    std::uint32_t partition_shape{1}, rejected_partition_shape{};
    std::uint32_t missing_ground_shape{};
    float ground_yaw{};
    unsigned partition_owner_change{};
    bool independent_bodies{}, mixed_owner_kinds{};
    unsigned piece_normal_fault{};
    float piece_normal_scale{1};
    std::uint32_t dynamic_piece{};
    std::uint32_t query_categories{1};
    float wall_half_width{10000},wall_half_height{10000},corner_slope{};
    bool nearby_obstruction{};
    bool anchor{}, malformed_empty{}, unreadable_fraction_lane{};
    unsigned anchor_block_at{};
    float anchor_obstacle{}; // A sheet this far in front of the wall blocks what crosses it.
    std::array<SurfaceGeometrySegment,40> anchor_segments{};
    bool allow_world_owner{}, reject_world_owner{}, changing_world_owner{};
    unsigned world_owner_calls{};
    unsigned reject_owner_at{},reject_shape_at{},shape_checks{},context_failure_after_owners{};
    SurfaceGeometryWorldOwner world_owner{{7,70,50331648},77,69,50331648,0,1234};
    SurfaceGeometryVector wall_normal{0,0,1}, wall_point{0,1.5f,0};
    SurfaceGeometryVector ground_origin{};
    SurfaceGeometryVector contact_velocity{};
    float contact_seconds{1.f/30.f};
    bool explicit_contact_motion{};
    std::array<SurfaceGeometrySegment,5> wall_segments{};
    Fixture() { running=this; table[1]=reinterpret_cast<std::uintptr_t>(&pop); allocator=reinterpret_cast<std::uintptr_t>(table.data()); }
    static std::uint64_t now(void* user) noexcept {
        auto& f=*static_cast<Fixture*>(user);const auto result=f.time;f.time+=f.clock_step;return result;
    }
    static bool current(void* user,const SurfaceGeometryContext& context) noexcept {
        const auto& f=*static_cast<Fixture*>(user); return !f.no_context && context==f.live &&
            (!f.context_failure_after_owners || f.world_owner_calls<f.context_failure_after_owners);
    }
    static std::uintptr_t world(std::uintptr_t context) { return context==running->live.client_context ? running->live.world : 0; }
    static void pop(std::uintptr_t,void*) { ++running->pops; if (running->throw_pop) throw std::runtime_error("pop failed"); }
    static void release(void*,std::uintptr_t) {
        check(running->pops==running->frees+1,"scope must pop before allocation release"); ++running->frees;
        if (running->throw_free) throw std::runtime_error("release failed");
    }
    static bool valid(const void* ptr) {
        const auto& b=*static_cast<const SurfaceGeometryBody*>(ptr);
        const auto call=++running->shape_checks;
        return call!=running->reject_shape_at && b.index!=running->rejected_partition_shape &&
            !running->bad_body && b.world==running->live.world && b.index!=UINT32_MAX && b.generation==running->generation;
    }
    static void* entity(void* out,const void* ptr) {
        auto& f=*running;
        const auto& body=*static_cast<const SurfaceGeometryBody*>(ptr);
        auto& value=*static_cast<std::array<std::uint64_t,2>*>(out);
        value={body.index>=100 ? (f.native_self ? 0u : f.live.self_entity) : f.unknown ? 0u : 20u,0};
        if(f.independent_bodies && body.index>1 && body.index<100)
            value[0]=(f.mixed_owner_kinds?body.index%2==0:!f.unknown)?1000u+body.index:0u;
        if (f.changed_owner && ++f.entities%2==0) ++value[0];
        return out;
    }
    static void* hit_body(const void* hit,void* out) {
        auto& f=*running;
        const auto& descriptor=*static_cast<const std::array<std::uint64_t,3>*>(hit);
        check(descriptor[0]==f.live.world && descriptor[1]==f.first,"complete nearest hit descriptor retained");
        auto& b=*static_cast<SurfaceGeometryBody*>(out);
        b={f.live.world, f.self_hit ? (f.native_self && !f.many_self ? 203u : static_cast<std::uint32_t>(100+f.calls)) :
            f.nearby_obstruction ? 3u : (f.partitioned_wall || f.partitioned_ground) ? f.partition_shape :
            f.seam && f.last_x>0 ? 2u : 1u,f.generation};
        return out;
    }
    static bool static_owner(void* user,const SurfaceGeometryBody& body,SurfaceGeometryWorldOwner& owner) noexcept {
        auto& f=*static_cast<Fixture*>(user);
        const auto call=++f.world_owner_calls;
        if(body.index>=100 || body.index==f.dynamic_piece || f.reject_world_owner || call==f.reject_owner_at)return false;
        owner=f.world_owner;
        if(f.independent_bodies && body.index>1) {
            owner.body.index+=7*body.index;owner.body.generation+=body.index;
            owner.index+=11*body.index;owner.generation+=body.index;
            owner.kind=(f.mixed_owner_kinds?body.index%2==0:!f.unknown)?1u:0u;
            owner.value=(owner.kind?1000u:2000u)+body.index;
        }
        if(body.index>1) switch(f.partition_owner_change) {
        case 1:++owner.body.index;break;case 2:++owner.body.generation;break;
        case 3:++owner.store;break;case 4:++owner.index;break;
        case 5:++owner.generation;break;case 6:++owner.kind;break;
        case 7:++owner.value;break;
        default:break;
        }
        if(f.changing_world_owner)owner.generation+=call;
        return true;
    }
    static bool component_owner(void* user,const SurfaceGeometryContext& context,
        const SurfaceGeometryBody& body,SurfaceGeometryWorldOwner& owner) noexcept {
        auto& f=*static_cast<Fixture*>(user);
        const auto call=++f.component_calls;
        if(context!=f.live || body.index<100 || !f.native_self || f.foreign_component ||
           call==f.reject_component_at)return false;
        owner=f.world_owner;
        if(f.changing_component)owner.generation+=call;
        return true;
    }
    static void* ray(std::uintptr_t world_value,editor::NativeSurfaceResult* result,const editor::NativeSurfaceRay* ray_value,const char*) {
        auto& f=*running; ++f.calls; f.time+=f.delay;
        if(f.contact_scene) {
            const SurfaceGeometryVector delta{ray_value->end[0]-ray_value->start[0],
                ray_value->end[1]-ray_value->start[1],ray_value->end[2]-ray_value->start[2]};
            const bool floor=std::abs(delta[0])<.00001f && std::abs(delta[2])<.00001f && delta[1]<0;
            f.anchor=!floor && surface_geometry_detail::dot(delta,f.wall_normal)>-.0001f; // Outward, or along the wall.
            f.wall=!floor && !f.anchor;
            f.first=f.anchor?0u:3u;
        }
        if(ray_value->start[0]==ray_value->end[0] && ray_value->start[2]==ray_value->end[2]) {
            f.time+=f.vertical_delay;++f.vertical_calls;
        } else {
            f.query_remainder_us+=f.clearance_delay_us;
            f.time+=f.query_remainder_us/1000;f.query_remainder_us%=1000;
        }
        result->world=f.wrong_world ? world_value+1 : world_value;
        result->scope[2]=1; result->allocator=1;
        result->data=reinterpret_cast<std::uintptr_t>(f.data.data());
        result->first=f.overflow ? UINT32_MAX : f.first; result->count=f.miss ? 0u : 2u;
        f.last_x=ray_value->start[0];
        const float x=ray_value->start[0], z=ray_value->start[2];
        const float local_x=std::cos(f.ground_yaw)*(x-f.ground_origin[0])-std::sin(f.ground_yaw)*(z-f.ground_origin[2]);
        const float local_z=std::sin(f.ground_yaw)*(x-f.ground_origin[0])+std::cos(f.ground_yaw)*(z-f.ground_origin[2]);
        const float height=f.roof ? 1.f : f.fold ? f.ground_origin[1]+std::abs(f.partitioned_ground?local_x:x)*2.f :
            f.ground_origin[1]+f.sx*(x-f.ground_origin[0])+f.sz*(z-f.ground_origin[2]);
        f.self_hit=f.many_self || (f.self && !ray_value->ignored_bodies[0]);
        if (f.self && ray_value->ignored_bodies[0]) {
            const auto* b=reinterpret_cast<const SurfaceGeometryBody*>(ray_value->ignored_bodies[0]);
            if(f.native_self) {
                // The native filter looks up the hit shape's owner index and
                // compares it with the request's +8 lane, not the shape ID.
                f.self_hit=f.many_self || b->index!=f.world_owner.index;
                check(b->world==f.live.world && b->generation==f.world_owner.generation,
                      "local exclusion carries the independently validated owner incarnation");
            } else check(b->world==f.live.world && b->generation==f.generation && b->index>=100,"native exclusions retain full body token");
        }
        if(f.spine_scene) {
            const auto local=[&](const std::array<float,4>& value) {
                const auto x=value[0]-f.scene_origin[0],z=value[2]-f.scene_origin[2];
                return std::array<float,4>{x*std::cos(f.scene_yaw)+z*std::sin(f.scene_yaw),
                    value[1]-f.scene_origin[1],-x*std::sin(f.scene_yaw)+z*std::cos(f.scene_yaw),0};
            };
            const auto a=local(ray_value->start),b=local(ray_value->end);
            const SurfaceGeometryVector delta{b[0]-a[0],b[1]-a[1],b[2]-a[2]};
            float nearest=2;SurfaceGeometryVector normal{};
            const auto admit=[&](float t,SurfaceGeometryVector n) {
                if(t>=0 && t<=1 && t<nearest){nearest=t;normal=n;}
            };
            for(bool landing:{false,true}) {
                const float dx=landing?std::cos(f.scene_hip):1.f,dz=landing?std::sin(f.scene_hip):0.f;
                const float cx=landing?4+(4+f.scene_gap)*dx:0,cz=landing?(4+f.scene_gap)*dz:0,cy=4-(landing?f.scene_drop:0);
                const float radial_x=(a[0]-cx)*dx+(a[2]-cz)*dz,y=a[1]-cy;
                const float vx=delta[0]*dx+delta[2]*dz,vy=delta[1];
                const float aa=vx*vx+vy*vy,bb=2*(radial_x*vx+y*vy),cc=radial_x*radial_x+y*y-16;
                const float disc=bb*bb-4*aa*cc;
                if(aa>0 && disc>=0)for(float sign:{-1.f,1.f}) {
                    const float t=(-bb+sign*std::sqrt(disc))/(2*aa);
                    const float hx=radial_x+t*vx,hy=y+t*vy;
                    if(hy<=0 && ((!landing && hx>=0 && hx<=4) || (landing && hx<=0 && hx>=-4)))
                        admit(t,{-hx/4*dx,-hy/4,-hx/4*dz});
                }
            }
            if(delta[1]!=0) {
                const float t=(4-a[1])/delta[1],crest_x=a[0]+t*delta[0];
                if(f.scene_gap<1 && crest_x>=4 && crest_x<=4+f.scene_gap)admit(t,{0,1,0});
            }
            if(f.scene_blocked && delta[0]!=0) {
                const float t=(4.5f-a[0])/delta[0],y=a[1]+t*delta[1];
                if(y>=4 && y<=15)admit(t,{-1,0,0});
            }
            result->count=nearest<=1?1u:0u;f.fractions[f.first]=std::min(nearest,1.f);
            f.curve_normal={normal[0]*std::cos(f.scene_yaw)-normal[2]*std::sin(f.scene_yaw),normal[1],
                normal[0]*std::sin(f.scene_yaw)+normal[2]*std::cos(f.scene_yaw)};
        } else if(f.curve_radius>0) {
            const auto local=[&](const std::array<float,4>& v) {
                const float dx=v[0]-f.curve_origin[0],dz=v[2]-f.curve_origin[2];
                return SurfaceGeometryVector{std::cos(f.curve_yaw)*dx+std::sin(f.curve_yaw)*dz,
                    v[1]-f.curve_origin[1]-f.curve_radius,-std::sin(f.curve_yaw)*dx+std::cos(f.curve_yaw)*dz};
            };
            const auto a=local(ray_value->start),b=local(ray_value->end);
            const auto d=surface_geometry_detail::sub(b,a);
            const double qa=double(d[0])*d[0]+double(d[1])*d[1];
            const double qb=2*(double(a[0])*d[0]+double(a[1])*d[1]);
            const double qc=double(a[0])*a[0]+double(a[1])*a[1]-double(f.curve_radius)*f.curve_radius;
            const double disc=qb*qb-4*qa*qc;
            float t=2;
            if(qa>0 && disc>=0)for(double sign:{-1.,1.}) {
                const auto root=static_cast<float>((-qb+sign*std::sqrt(disc))/(2*qa));
                if(root>=0 && root<=1)t=std::min(t,root);
            }
            if(t>1)result->count=0;
            f.fractions[f.first]=std::min(t,1.f);
            const auto hit=vert_math::add(a,vert_math::scale(d,t));
            f.curve_normal={-hit[0]/f.curve_radius*std::cos(f.curve_yaw),-hit[1]/f.curve_radius,
                -hit[0]/f.curve_radius*std::sin(f.curve_yaw)};
            if(f.partitioned_wall)f.partition_shape=hit[2]<-.1f?2u:hit[2]>.1f?3u:1u;
            if(f.missing_ground_shape==f.partition_shape)result->count=0;
        } else if (f.wall) {
            SurfaceGeometryVector start{}, end{};
            for (unsigned axis=0;axis<3;++axis) { start[axis]=ray_value->start[axis]; end[axis]=ray_value->end[axis]; }
            if(f.calls<=f.wall_segments.size())f.wall_segments[f.calls-1]={start,end};
            const SurfaceGeometryVector tangent{-f.wall_normal[2],0,f.wall_normal[0]};
            const auto relative=surface_geometry_detail::sub(start,f.wall_point);
            const float sideways=surface_geometry_detail::dot(relative,tangent);
            if(f.partitioned_wall) {
                auto vertical=surface_geometry_detail::cross(tangent,f.wall_normal);
                check(surface_geometry_detail::unit(vertical),"partition fixture has a vertical wall-plane basis");
                const float upwards=surface_geometry_detail::dot(relative,vertical);
                f.partition_shape=sideways<-.3f?2u:sideways>.3f?3u:upwards<-.3f?4u:upwards>.3f?5u:1u;
            }
            const float distance=surface_geometry_detail::dot(relative,f.wall_normal)-f.corner_slope*std::abs(sideways);
            const float length=surface_geometry_detail::dot(surface_geometry_detail::sub(start,end),f.wall_normal);
            f.fractions[f.first]=f.self_hit ? .1f : distance/length;
            if(f.fractions[f.first]<0 || f.fractions[f.first]>1)result->count=0;
            if ((f.upper_gap && start[1]>f.wall_point[1]+.1f) ||
                (f.lower_gap && start[1]<f.wall_point[1]-.1f)) result->count=0;
            if(std::abs(sideways)>f.wall_half_width || std::abs(relative[1])>f.wall_half_height)result->count=0;
        } else {
            if(f.partitioned_ground) {
                f.partition_shape=local_x<-.12f?2u:local_x>.12f?3u:local_z<-.12f?4u:local_z>.12f?5u:1u;
                if(f.partition_shape==f.missing_ground_shape)result->count=0;
            }
            f.fractions[f.first]=f.self_hit ? .1f : (ray_value->start[1]-height)/(ray_value->start[1]-ray_value->end[1]);
        }
        f.fractions[f.first+1]=(f.wall || f.curve_radius>0 || f.spine_scene) ? 1.f : .9f;
        if (f.bad_fraction) f.fractions[f.first]=std::numeric_limits<float>::quiet_NaN();
        f.data[1]=f.bad_data ? 0 : reinterpret_cast<std::uintptr_t>(f.fractions.data());
        if (f.edge && x>0) result->count=0;
        if(f.anchor) {
            check(ray_value->filter==*editor::surface_query_filter(body_query::QueryPreset::all),
                  "anchor clearance includes all categorized collision shapes");
            if(f.calls<=f.anchor_segments.size()) {
                auto& segment=f.anchor_segments[f.calls-1];
                std::copy_n(ray_value->start.begin(),3,segment.start.begin());
                std::copy_n(ray_value->end.begin(),3,segment.end.begin());
            }
            const auto beside=[&](const std::array<float,4>& at) {
                return surface_geometry_detail::dot({at[0]-f.wall_point[0],at[1]-f.wall_point[1],at[2]-f.wall_point[2]},
                    f.wall_normal)-f.anchor_obstacle;
            };
            const bool crossed=f.anchor_obstacle>0 && beside(ray_value->start)*beside(ray_value->end)<=0;
            result->count=(f.calls==f.anchor_block_at || crossed || f.self_hit)?1u:0u;
            result->first=f.malformed_empty?3u:0u;
            f.fractions[0]=f.bad_fraction?std::numeric_limits<float>::quiet_NaN():.5f;
            if(!result->count)f.data[1]=0; // Native empty-vector storage may be null.
        }
        if((f.wall || f.partitioned_ground || f.curve_radius>0 || f.spine_scene) && result->count) {
            SurfaceGeometryVector measured=(f.curve_radius>0 || f.spine_scene)?f.curve_normal:
                f.wall?f.wall_normal:SurfaceGeometryVector{-f.sx,1,-f.sz};
            if(f.partitioned_ground)check(surface_geometry_detail::unit(measured),"ground normal fixture normalizes slope");
            if(f.partition_shape>1)for(float& axis:measured)axis*=f.piece_normal_scale;
            if(f.partition_shape>1 && f.piece_normal_fault) {
                auto right=f.wall?SurfaceGeometryVector{-f.wall_normal[2],0,f.wall_normal[0]}:SurfaceGeometryVector{measured[1],-measured[0],0};
                check(surface_geometry_detail::unit(right),"obstruction fixture has a tangent direction");
                if(f.piece_normal_fault==1)for(unsigned axis=0;axis<3;++axis)measured[axis]=.8f*measured[axis]+.6f*right[axis];
                if(f.piece_normal_fault==2)for(float& axis:measured)axis=-axis;
                if(f.piece_normal_fault==3)measured={0,0,0};
            }
            if(f.zero_fraction && f.self_hit)f.fractions[f.first]=0;
            for(unsigned axis=0;axis<3;++axis) {
                f.hit_positions[f.first][axis]=ray_value->start[axis]+
                    (ray_value->end[axis]-ray_value->start[axis])*f.fractions[f.first];
                f.hit_normals[f.first][axis]=measured[axis]*(f.reversed_normal?-1.f:1.f);
            }
            if(f.bad_position)f.hit_positions[f.first][0]+=.1f;
            if(f.bad_normal)f.hit_normals[f.first][0]=std::numeric_limits<float>::quiet_NaN();
        }
        // Model the pinned native query's category AND gate, independently of
        // the production caller's preset selection. Categories are not materials.
        if(!(ray_value->filter&f.query_categories))result->count=0;
        f.data[3]=reinterpret_cast<std::uintptr_t>(f.hit_positions.data());
        f.data[4]=f.missing_normal?0:reinterpret_cast<std::uintptr_t>(f.hit_normals.data());
        if(f.self_hit)for(unsigned axis=0;axis<3;++axis)f.hit_positions[f.first][axis]+=f.self_position_offset[axis];
        if(f.self_hit && f.self_vector_fault) {
            if(f.self_vector_fault==1)f.hit_normals[f.first]={0,0,0,0};
            if(f.self_vector_fault==2)for(float& axis:f.hit_normals[f.first])axis=-axis;
            if(f.self_vector_fault==3)f.hit_positions[f.first][0]=std::numeric_limits<float>::quiet_NaN();
            if(f.self_vector_fault==4)f.data[4]=0;
            if(f.self_vector_fault==5)f.data[3]=0;
        }
        if (f.changed_context) ++f.live.world_generation;
        if (f.throw_query) throw std::runtime_error("partial result");
        return result;
    }
    SurfaceGeometryNativeApi api() {
        SurfaceGeometryNativeApi api;
        api.base=live.owner[0];
        api.surface={&world,&ray,[]() -> std::uintptr_t {return reinterpret_cast<std::uintptr_t>(&running->allocator);},&release,true};
        api.surface.contact_ready=contact_ready;
        api.picking.hit_body=&hit_body; api.picking.body_valid=&valid; api.picking.body_entity=&entity; api.picking.ready=true;
        api.user=this; api.now=&now; api.current=&current; api.read_bytes=&surface_geometry_test_read;
        if(allow_world_owner)api.static_world_owner=&static_owner;
        if(native_self)api.local_component_owner=&component_owner;
        api.current_failure=[](void*)noexcept{return "fixture_frame_lock_busy";};
        return api;
    }
    static SurfaceGeometryRequest request() {
        SurfaceGeometryRequest request;
        constexpr std::array<std::array<float,2>,5> offsets{{{0,0},{-.25f,0},{.25f,0},{0,-.25f},{0,.25f}}};
        for (std::size_t i=0;i<5;++i) request.segments[i]={{offsets[i][0],3,offsets[i][1]},{offsets[i][0],-3,offsets[i][1]}};
        return request;
    }
    SurfaceGeometrySample query() {
        const auto context=live;
        auto result=query_surface_geometry(api(),context,request());
        check(calls==pops && calls==frees,"all result scopes released on every path");
        return result;
    }
    SurfaceGeometrySample query_wall(SurfaceGeometryVector point,SurfaceGeometryVector normal,
                                     SurfaceGeometryBody body={7,1,9}) {
        wall=true;
        const auto context=live;
        const SurfaceGeometryVector velocity=explicit_contact_motion?contact_velocity:
            SurfaceGeometryVector{-normal[0],-normal[1],-normal[2]};
        const auto result=query_wall_geometry(api(),context,body,point,normal,velocity,contact_seconds);
        check(calls==pops && calls==frees,"wall query releases every native result scope");
        return result;
    }
    SurfaceGeometrySample query_wall() {return query_wall(wall_point,wall_normal);}
    SurfaceGeometrySample query_motion(SurfaceGeometryVector velocity={0,0,-10},float seconds=1.f/30.f) {
        wall=true;live.native.airborne=true;live.phase=SurfaceGeometryPhase::motion_admission;
        const auto ctx=live;
        const auto result=query_motion_wall(api(),ctx,{0,1.3f,.4f},{0,1,0},velocity,seconds);
        check(calls==pops && calls==frees,"motion query releases native result allocations");return result;
    }
    SurfaceGeometryAnchor query_anchor(SurfaceGeometryVector root={0,1.5f,.2f},
        std::span<const SurfaceGeometryVector> offsets=std::span<const SurfaceGeometryVector>{},
        SurfaceGeometryVector board_offset={}) {
        anchor=true;first=0;
        const std::array<SurfaceGeometryVector,2> measured{{{-.2f,.3f,0},{.2f,-.3f,0}}};
        if(offsets.data()==nullptr)offsets=measured;
        const auto context=live;
        auto result=query_wallplant_anchor(api(),context,{7,1,generation},wall_point,wall_normal,root,board_offset,offsets);
        check(calls==pops && calls==frees,"anchor query releases every original native result scope");
        return result;
    }

};
}
namespace dingosdk {
bool surface_geometry_test_read(std::uintptr_t at,void* out,std::size_t size) noexcept {
    auto* f=Fixture::running;
    const auto fractions=reinterpret_cast<std::uintptr_t>(f->fractions.data());
    if(f->unreadable_fraction_lane && at==reinterpret_cast<std::uintptr_t>(f->data.data())+8)return false;
    if (f->read_fail && at>=fractions && at-fractions<sizeof f->fractions) return false;
    const auto data=reinterpret_cast<std::uintptr_t>(f->data.data());
    const auto positions=reinterpret_cast<std::uintptr_t>(f->hit_positions.data());
    const auto normals=reinterpret_cast<std::uintptr_t>(f->hit_normals.data());
    if((at>=data+3*sizeof(std::uintptr_t) && at<data+sizeof f->data) ||
       (at>=positions && at-positions<sizeof f->hit_positions) ||
       (at>=normals && at-normals<sizeof f->hit_normals))++f->vector_reads;
    const auto copy=[&](const void* begin,std::size_t length) {
        const auto base=reinterpret_cast<std::uintptr_t>(begin);
        if (at<base || size>length || at-base>length-size) return false;
        std::memcpy(out,reinterpret_cast<const void*>(at),size); return true;
    };
    return copy(f->fractions.data(),sizeof f->fractions) || copy(f->data.data(),sizeof f->data) ||
        copy(f->hit_positions.data(),sizeof f->hit_positions) || copy(f->hit_normals.data(),sizeof f->hit_normals) ||
        copy(f->table.data(),sizeof f->table) || copy(&f->allocator,sizeof f->allocator);
}
}

#include "Extension/Skater/prepared_contact_motion.h"
namespace {
unsigned prepared_scope_calls{};
dingosdk::surface_probe::Vec prepared_scope_velocity{0,0,-10};
float prepared_scope_away{.4f};
bool prepared_scope_closes{true};
}
namespace dingosdk::local_surface_scope {
// The actual native callback scope is covered by local_surface_scope_tests.
// This fixture exercises the production input/query/response join and closing
// fence without substituting the surface queries or their native result ABI.
bool visit_prepared_motion(const skater_control::Frame& frame,std::uintptr_t rig,
        std::uintptr_t caller,MotionVisitor visitor,void* user) noexcept {
    ++prepared_scope_calls;
    auto& fixture=*Fixture::running;
    if(rig!=frame.owner.rig || caller!=77 || !frame.valid)return false;
    Context scope;scope.owner=fixture.live.owner;scope.native=Observation::from_frame(frame);
    scope.client_context=fixture.live.client_context;scope.world=fixture.live.world;
    scope.world_generation=fixture.live.world_generation;scope.self_entity=fixture.live.self_entity;
    scope.self_generation=fixture.live.self_generation;scope.phase=surface_probe::Phase::motion_admission;
    const auto existing=fixture.api();
    Api api;api.base=existing.base;api.surface=existing.surface;
    api.picking={existing.picking.hit_body,existing.picking.body_valid,existing.picking.body_entity,true};
    api.user=&fixture;api.now=existing.now;api.read_bytes=existing.read_bytes;
    api.static_world_owner=existing.static_world_owner;
    api.current=[](void* value,const Context& current)noexcept {
        auto& f=*static_cast<Fixture*>(value);
        return !f.changed_context && current.world_generation==f.live.world_generation;
    };
    const PreparedMotion measured{{0,1.3f,prepared_scope_away},{0,0,0},{0,1,0},prepared_scope_velocity,fixture.time};
    return visitor(user,api,scope,measured) && prepared_scope_closes;
}
}
#include "arcade_vert_runtime_scenarios.h"
void generic_patch_checks() {
    // The extracted implementation accepts the standalone control observation,
    // not an Arcade input history or a mode-enabled flag.
    using Context=local_surface_scope::Context;
    const auto context=[](const Fixture& f) {
        Context c;c.owner=f.live.owner;c.client_context=f.live.client_context;c.world=f.live.world;
        c.world_generation=f.live.world_generation;c.self_entity=f.live.self_entity;
        c.self_generation=f.live.self_generation;c.phase=f.live.phase;
        auto& n=c.native;n.valid=true;n.required=true;
        n.owner={c.owner[0],c.owner[1],c.owner[2],c.owner[3],c.owner[4]};
        n.owner_generation=1;n.contact_generation=2;n.action_generation=3;
        n.generations={1,2,3};n.physics_step=1;n.sampled_at=1000;
        n.airborne=true;n.airborne_episode=1;n.air_departure=1;return c;
    };
    for(unsigned fault=0;fault<12;++fault) {
        Fixture f;f.partitioned_ground=true;f.sx=-.75f;
        f.unknown=f.allow_world_owner=true;
        const auto c=context(f);const auto original=f.api();
        surface_probe::Api<Context> api;
        api.base=original.base;api.surface=original.surface;api.static_world_owner=original.static_world_owner;
        api.picking={original.picking.hit_body,original.picking.body_valid,original.picking.body_entity,true};
        api.user=&f;api.now=original.now;api.read_bytes=original.read_bytes;
        api.current=[](void* value,const Context& scope)noexcept {
            const auto& fixture=*static_cast<Fixture*>(value);
            return !fixture.no_context && scope.world_generation==fixture.live.world_generation;
        };
        local_surface_scope::LandingProbe probe;
        probe.hint=std::array<float,3>{0,0,0};probe.deadline=1100;
        body_query::Budget budget{};
        unsigned rays=1;
        if(fault==1)rays=0;
        if(fault==2)budget.used=64;
        if(fault==3)probe.deadline=f.time;
        if(fault==4)api.static_world_owner=nullptr;
        if(fault==5)f.bad_normal=true;
        if(fault==6)f.reversed_normal=true;
        if(fault==7)f.bad_position=true;
        if(fault==8)probe.hint=std::array<float,3>{0,.11f,0};
        if(fault==9)f.changing_world_owner=true;
        if(fault==10)f.changed_context=true;
        if(fault==11)f.reject_world_owner=true;
        probe.sample(api,c,budget,rays);
        check((probe.face.world_owner.value!=0)==(fault==0),"landing probe requires authentic face and budgets");
        if(fault==0) {
            check(std::abs(probe.face.normal[0]-.6f)<.001f && std::abs(probe.face.normal[1]-.8f)<.001f &&
                !rays && budget.used==1 && f.calls==1,"landing charges its measured cast");
        }
        check(f.calls==f.pops && f.calls==f.frees,"landing frees all query allocations");
    }
    for(unsigned fault=0;fault<15;++fault) {
        Fixture f;f.wall=f.unknown=f.allow_world_owner=true;
        const auto c=context(f);const auto original=f.api();
        local_surface_scope::Api api;
        api.base=original.base;api.surface=original.surface;api.static_world_owner=original.static_world_owner;
        api.picking={original.picking.hit_body,original.picking.body_valid,original.picking.body_entity,true};
        api.user=&f;api.now=original.now;api.read_bytes=original.read_bytes;
        api.current=[](void* value,const Context& scope)noexcept {
            const auto& fixture=*static_cast<Fixture*>(value);
            return !fixture.no_context && scope.world_generation==fixture.live.world_generation;
        };
        const float x=fault==1?.6f:0.f,z=fault==1?-.8f:-1.f;
        const float up=fault==1?.42f:fault==2?.46f:fault==11?-.05f:0.f;
        const float h=std::sqrt(1-up*up);
        f.wall_normal={x*h,up,z*h};f.wall_point={5,3.1f,7};
        local_surface_scope::LandingProbe probe;
        probe.hint=f.wall_point;probe.deadline=1100;
        std::array<surface_probe::Segment,3> tail{};
        for(unsigned i=0;i<3;++i) {
            const float lane=i==1?.30f:i==2?-.30f:0.f;
            const float px=5+.12f*x-z*lane,pz=7+.12f*z+x*lane;
            tail[i]={{px,4.70f,pz},{px,3.22f,pz}};
        }
        if(fault==3)std::swap(tail[1],tail[2]);
        if(fault==4)tail[0].end[1]+=.1f;
        if(fault==5)tail[2].start[1]-=.1f;
        if(fault==6)tail[2].end[0]+=.10f;
        if(fault==7)f.reversed_normal=true;
        if(fault==8)f.reject_world_owner=true;
        if(fault==9)f.wall_normal={.6f,0,-.8f};
        if(fault==10)f.wall_point[2]+=.04f;
        if(fault==12)probe.deadline=f.time;
        check(!probe.prepare(true,44,tail),"a truncated lip sweep cannot become ordinary flight");
        check(probe.prepare(false,30,tail) && !probe.outward,"ordinary landing still accepts a short sweep");
        if(fault<3) {
            // A caller beside the wall names the way out. The measurement is the same.
            auto beside=probe;
            check(!beside.beside({x,.1f,z}) && !beside.beside({.5f*x,0,.5f*z}) && !beside.outward,"a wall needs a level unit direction");
            check(beside.beside({x,0,z}) && beside.waiting(),"a named wall waits for its measurement");
            body_query::Budget casts{63u};
            unsigned one=1;
            beside.sample(api,c,casts,one);
            check(beside.lip()==(fault<2) && !one,"a named wall is measured, never trusted");
            f.calls=f.pops=f.frees=0;
        }
        const bool prepared=probe.prepare(true,45,tail);
        check(prepared==(fault<3 || fault>6),"requested lip requires all three ordered terminal strips");
        if(fault>=3 && fault<=6) {
            check(!probe.outward,"malformed corridor cannot select a horizontal measurement");
            continue;
        }
        check(probe.outward.has_value(),"only the exact final lane layout selects a horizontal cast");
        body_query::Budget budget{fault==13?64u:63u};
        unsigned rays=fault==14?0u:1u;
        probe.sample(api,c,budget,rays);
        check(probe.lip()==(fault<2) && bool(probe.face.world_owner.value)==(fault<3),
            "the measured horizontal face needs an aligned original static normal and current budget");
        if(fault<3)check(!rays && budget.used==64 && f.calls==1 &&
            std::abs(probe.face.point[1]-3.10f)<.001f,"a single final ray measures exactly the requested height");
        check(probe.waiting()==(fault>12),"only a spent budget leaves the wall for the next step");
        if(fault>12) {
            // Long falls: the sweep used the step's last ray (AC224).
            body_query::Budget next{63u};
            unsigned more=1;
            probe.sample(api,c,next,more);
            check(probe.lip() && !probe.waiting() && !more && next.used==64,"the next step measures the wall it waited for");
            more=1;probe.sample(api,c,next,more);
            check(more==1,"a measured wall is not cast again");
        }
        check(f.calls==f.pops && f.calls==f.frees,"horizontal measurement releases every native result");
    }
    for(float extent:{.2f,24.f*.0254f,1.1f})for(unsigned fault=0;fault<8;++fault) {
        Fixture f;f.wall=true;f.live.phase=SurfaceGeometryPhase::motion_admission;
        const auto c=context(f);const auto original=f.api();
        surface_probe::Api<Context> api;
        api.base=original.base;api.surface=original.surface;
        api.picking={original.picking.hit_body,original.picking.body_valid,original.picking.body_entity,true};
        api.user=&f;api.now=original.now;api.read_bytes=original.read_bytes;
        api.current=[](void* value,const Context& scope)noexcept {
            const auto& fixture=*static_cast<Fixture*>(value);
            return !fixture.no_context && scope.world_generation==fixture.live.world_generation;
        };
        surface_patch::PatchRequest request{extent,extent,.1f};
        if(fault==1)request.half_width=0;
        if(fault==2)request.half_height=std::numeric_limits<float>::quiet_NaN();
        if(fault==3)request.half_width=2.01f;
        if(fault==4)request.maximum_normal_y=1;
        if(fault==5)f.upper_gap=true;
        if(fault==6)f.changed_context=true;
        if(fault==7)f.time=1151;
        const auto result=surface_patch::query_patch(api,c,{7,1,9},f.wall_point,
            f.wall_normal,{0,0,-1},1.f/30.f,request);
        check(result.valid==(fault==0),"standalone context supports bounded patch selection and retains invalidation");
        if(result.valid) {
            check(result.context==c && result.queried_at==1000 && result.body==surface_probe::Shape{7,1,9},
                "generic patch retains original observation and complete native shape identity");
            check(std::abs(f.wall_segments[1].start[0]-extent)<.00001f &&
                std::abs(f.wall_segments[3].start[1]-(f.wall_point[1]-extent))<.00001f,
                "caller footprint controls both axes without changing measured plane");
        }
        if(fault>=1 && fault<=4)check(f.calls==0,"invalid geometric policy cannot reach a native cast");
        check(f.calls==f.pops && f.calls==f.frees,"generic patch always releases native results");
    }
    const float bad=std::numeric_limits<float>::infinity();
    for(float value:{-1.f,0.f,2.01f,bad}) {
        Fixture f;f.wall=true;auto motion=surface_patch::MotionRequest{{.6f,.6f,.1f},.2f,value,.1f};
        check(!surface_patch::query_motion(f.api(),f.live,{0,1.3f,.4f},{0,1,0},{0,0,-10},
            1.f/30.f,motion).valid && !f.calls,"invalid forward reach cannot issue a query");
        const std::array<surface_probe::Vec,1> supports{{{0,0,0}}};
        check(!surface_patch::query_anchor(f.api(),f.live,{7,1,9},f.wall_point,f.wall_normal,
            {0,1.5f,.2f},{0,0,0},supports,{value,.7f,.1f}).valid && !f.calls,
            "invalid stand-off distance cannot issue a clearance query");
    }
}
void prepared_contact_checks() {
    using namespace dingosdk;
    surface_patch::ContactRequest request;
    request.motion={{24.f*.0254f,24.f*.0254f,.1f},8.1f*.0254f,10.f*.0254f,.1f};
    request.anchor={27.6f*.0254f,27.6f*.0254f,.1f};
    request.minimum_clearance=24.f*.0254f;
    constexpr std::array<std::array<float,2>,5> offsets{{{0,0},{-.25f,0},{.25f,0},{0,-.25f},{0,.25f}}};
    for(unsigned i=0;i<5;++i)request.floor[i]={{offsets[i][0],.75f,offsets[i][1]},
        {offsets[i][0],-5.f,offsets[i][1]}};
    const std::array<surface_probe::Vec,1> supports{{{0,0,0}}};
    for(unsigned fault=0;fault<13;++fault) {
        Fixture f;f.contact_scene=true;f.allow_world_owner=true;f.unknown=true;
        f.live.phase=surface_probe::Phase::motion_admission;f.live.native.airborne=true;
        auto selected=request;auto api=f.api();auto root=surface_probe::Vec{0,1.3f,.4f};
        if(fault==1)selected.minimum_clearance=2;
        if(fault==2)f.wall_half_width=.3f;
        if(fault==3)f.anchor_block_at=12;
        if(fault==4)f.changed_owner=true;
        if(fault==5)f.time=1151;
        if(fault==6)f.changing_world_owner=true;
        if(fault==7)selected.floor[0].end[1]=21;
        if(fault==8)selected.anchor.maximum_displacement=.1f;
        if(fault==9)api.static_world_owner=nullptr;
        if(fault==10)api.surface.contact_ready=false;
        if(fault==11)f.delay=20;
        if(fault==12)root[0]=std::numeric_limits<float>::quiet_NaN();
        const char* phase{};surface_patch::Trace trace;
        const auto sample=surface_patch::query_contact(api,f.live,root,{0,0,0},{0,1,0},{0,0,-10},
            1.f/30.f,supports,selected,{},&trace,&phase);
        check(sample.valid==(fault==0),"composed native contact preparation keeps wall, floor, anchor and ownership gates");
        if(sample.valid) {
            check(sample.wall.valid && sample.floor.valid && sample.anchor.valid &&
                sample.wall.context==f.live && sample.floor.context==f.live &&
                std::abs(sample.clearance-1.3f)<.00001f &&
                std::abs(sample.anchor.target[2]-.70104f)<.00001f &&
                sample.anchor.checked_rays==3 && std::string_view(phase)=="contact_publication",
                "contact transaction retains actual query/anchor evidence without changing accepted dimensions");
        }
        check(f.calls==f.pops && f.calls==f.frees,"composed query releases all native result scopes");
        if(fault==7 || fault==9 || fault==10 || fault==12)
            check(!f.calls,"malformed contact request or unauthenticated API refuses before native queries");
    }
}
void prepared_motion_bridge_checks() {
    using namespace dingosdk;
    using Result=prepared_contact_motion::Result;
    for(unsigned fault=0;fault<12;++fault) {
        Fixture fixture;fixture.contact_scene=true;fixture.allow_world_owner=true;fixture.unknown=true;
        fixture.live.phase=surface_probe::Phase::motion_admission;fixture.live.native.airborne=true;
        prepared_scope_calls=0;prepared_scope_closes=fault!=4;
        control_program::PreparedMotionExecution execution;
        execution.frame.valid=true;execution.frame.owner={1,2,3,4,5};execution.frame.owner_generation=1;
        execution.frame.contact_generation=2;execution.frame.action_generation=3;
        execution.frame.physics_step=1;execution.frame.sampled_at=1000;execution.frame.physics_seconds=1.f/30.f;
        execution.frame.airborne=true;execution.frame.airborne_episode=1;execution.frame.air_departure=1;execution.frame.state=201;
        execution.request={{1,1,1,0,{1,2,3,4,5}},12,1,1,1150,0x3e030};
        execution.press_frame=execution.frame;execution.pressed_at=1000;
        prepared_contact_motion::Request request;request.input=execution.request;
        request.geometry.motion={{24.f*.0254f,24.f*.0254f,.1f},8.1f*.0254f,10.f*.0254f,.1f};
        request.geometry.anchor={27.6f*.0254f,27.6f*.0254f,.1f};request.geometry.minimum_clearance=24.f*.0254f;
        constexpr std::array<std::array<float,2>,5> offsets{{{0,0},{-.25f,0},{.25f,0},{0,-.25f},{0,.25f}}};
        for(unsigned i=0;i<5;++i)request.geometry.floor[i]={{offsets[i][0],.75f,offsets[i][1]},
            {offsets[i][0],-5.f,offsets[i][1]}};
        request.response={.34202015f,225.f*.0254f,200.f*.0254f,500.f*.0254f,.1f,.01f*.0254f,.0001f*.0254f};
        request.hold_ms=160;
        if(fault==1)++request.input.binding.epoch;
        if(fault==2)request.hold_ms=0;
        if(fault==3)request.hold_ms=1001;
        if(fault==5)fixture.time=1150;
        if(fault==6)fixture.wall_half_width=.3f;
        if(fault==7)request.response.minimum_speed=-1;
        if(fault==8)fixture.delay=20;
        if(fault==9)request.geometry.minimum_clearance=2;
        if(fault==10)request.input.valid_until++;
        prepared_contact_motion::Prepared output;output.hold_ms=999;
        const auto result=prepared_contact_motion::prepare(execution,request,5,fault==11?78:77,output);
        const auto expected=fault==0?Result::ready:
            (fault==4 || fault==6 || fault==9 || fault==11)?Result::waiting:Result::refused;
        check(result==expected,"preparation bridge distinguishes bounded geometry waits from malformed or expired requests");
        if(result==Result::ready) {
            check(output.context.native.physics_step==execution.frame.physics_step &&
                output.hold_ms==160 && output.sampled_at==1000 && output.input.request.sequence==1 &&
                output.geometry.anchor.valid && output.response &&
                std::abs(output.response.velocity[1]-12.7f)<.00001f &&
                std::abs(output.response.velocity[2]-5.08f)<.00001f,
                "prepared transaction retains original input, actual anchor and caller-selected physical rebound");
        } else check(!output.hold_ms && !output.geometry.valid && !output.response,
            "failed closing scope cannot leak a partially prepared physical command");
        if(fault==1 || fault==2 || fault==3 || fault==7 || fault==10)
            check(!prepared_scope_calls,"changed request or malformed selection never opens native query scope");
        check(fixture.calls==fixture.pops && fixture.calls==fixture.frees,
            "preparation bridge releases query allocations even on expired or interrupted evidence");
    }
    prepared_scope_closes=true;
}
dingosdk::prepared_contact_motion::Request plant_request(dingosdk::control_program::PreparedMotionExecution& execution) {
    auto& f=execution.frame;f.valid=f.airborne=true;f.owner={1,2,3,4,5};f.owner_generation=1;f.contact_generation=2;f.action_generation=3;
    f.physics_step=1;f.sampled_at=1000;f.physics_seconds=1.f/30.f;f.airborne_episode=f.air_departure=1;f.state=201;
    execution.request={{1,1,1,0,{1,2,3,4,5}},12,1,1,1150,0x3e030};
    execution.press_frame=f;execution.pressed_at=1000;
    dingosdk::prepared_contact_motion::Request request;request.input=execution.request;
    request.geometry.motion={{.02f,.02f,.1f},.2f,.254f,.1f};
    request.geometry.anchor={.70104f,.70104f,.1f};request.geometry.minimum_clearance=.6096f;
    constexpr std::array<std::array<float,2>,5> offsets{{{0,0},{-.25f,0},{.25f,0},{0,-.25f},{0,.25f}}};
    for(unsigned i=0;i<5;++i)request.geometry.floor[i]={{offsets[i][0],.75f,offsets[i][1]},{offsets[i][0],-5.f,offsets[i][1]}};
    request.response={.34202015f,5.715f,5.08f,12.7f,.1f,.000254f,.00000254f};request.hold_ms=160;
    return request;
}
// A nearer place serves when something stands where the skater would be put.
void near_wall_checks() {
    using namespace dingosdk;
    // Obstacle and board distances from the wall, and the place expected.
    const std::array<std::array<float,3>,5> cases{{{0,.4f,.70104f},{.5f,.4f,.4f},{.5f,.3f,.3f},{.2f,.4f,0},{.35f,.3f,.3f}}};
    for(const auto& [obstacle,away,expected]:cases) {
        Fixture fixture;fixture.contact_scene=true;fixture.allow_world_owner=true;fixture.unknown=true;fixture.anchor_obstacle=obstacle;
        fixture.live.phase=surface_probe::Phase::motion_admission;fixture.live.native.airborne=true;
        control_program::PreparedMotionExecution execution;const auto request=plant_request(execution);
        prepared_scope_away=away;
        prepared_contact_motion::Prepared output;
        const auto result=prepared_contact_motion::prepare(execution,request,5,77,output);
        check((result==prepared_contact_motion::Result::ready)==(expected>0),"a wall is taken from whichever place beside it is free, and only then");
        if(expected>0)check(std::abs(output.geometry.anchor.target[2]-expected)<.0001f,"the nearer place is used only when the usual one is blocked");
        check(fixture.calls==fixture.pops && fixture.calls==fixture.frees,"a second place releases every native result");
    }
    prepared_scope_away=.4f;
}
// The touch itself takes the speed. The press still belongs to that approach.
void touched_wall_checks() {
    using namespace dingosdk;
    using Result=prepared_contact_motion::Result;
    struct Case {surface_probe::Vec now,before;std::uint64_t step;Result expected;bool touched;};
    const std::array<Case,8> cases{{
        {{0,0,-10},{0,0,-10},1,Result::ready,false},
        {{0,-2,0},{0,0,-10},1,Result::ready,true},
        {{0,-1,.8f},{0,0,-10},1,Result::ready,true},
        {{2,-1,.3f},{2,0,-9},1,Result::ready,true},
        {{0,-2,0},{0,0,0},0,Result::waiting,false},     // Nothing recorded.
        {{0,-2,.8f},{0,0,10},1,Result::waiting,false},  // Was leaving the wall.
        {{0,-1,.8f},{10,0,-1},1,Result::waiting,false}, // Slid along it.
        {{0,-1,6},{0,0,-10},1,Result::refused,false}}}; // Already thrown back harder than a plant would.
    for(const auto& c:cases) {
        Fixture fixture;fixture.contact_scene=true;fixture.allow_world_owner=true;fixture.unknown=true;
        fixture.live.phase=surface_probe::Phase::motion_admission;fixture.live.native.airborne=true;
        control_program::PreparedMotionExecution execution;const auto request=plant_request(execution);
        execution.approach={{0,1.3f,.5f},c.before,1.f/30.f,c.step};
        prepared_scope_velocity=c.now;
        prepared_contact_motion::Prepared output;
        const auto result=prepared_contact_motion::prepare(execution,request,5,77,output);
        check(result==c.expected,"a wall just touched is taken from the recorded approach, and nothing else is");
        if(result==Result::ready) {
            check(output.touched==c.touched && output.approach==(c.touched?c.before:c.now) && output.measured.velocity==c.now,
                "the approach is the live one while it still leads to the wall");
            check(output.response.velocity[2]>0 && output.response.velocity[1]==12.7f,"the rebound leaves the wall");
        }
        check(fixture.calls==fixture.pops && fixture.calls==fixture.frees,"a second look releases every native result");
    }
    prepared_scope_velocity={0,0,-10};
}
// Out of a ramp the skater rises and falls faster than they near the wall behind it.
// Looking along the whole velocity then ends short of the wall except at the very top.
void level_probe_checks() {
    using namespace dingosdk;
    using Result=prepared_contact_motion::Result;
    struct Case {surface_probe::Vec velocity;bool plain,level;};
    const std::array<Case,6> cases{{
        {{.05f,0,-.3f},true,true},{{.05f,1.5f,-.6f},false,true},{{.05f,-.9f,-.3f},false,true},
        {{.05f,-2.5f,-.3f},false,true},{{.05f,1.5f,.6f},false,false},{{0,-2,0},false,false}}};
    for(const auto& c:cases)for(bool level:{false,true}) {
        Fixture fixture;fixture.contact_scene=true;fixture.allow_world_owner=true;fixture.unknown=true;
        fixture.live.phase=surface_probe::Phase::motion_admission;fixture.live.native.airborne=true;
        control_program::PreparedMotionExecution execution;auto request=plant_request(execution);
        request.geometry.motion.extension=.75f;
        request.response.minimum_incidence=.05f;request.level_probe=level;
        prepared_scope_away=.68f;prepared_scope_velocity=c.velocity;
        prepared_contact_motion::Prepared output;
        const auto result=prepared_contact_motion::prepare(execution,request,5,77,output);
        check(result==((level?c.level:c.plain)?Result::ready:Result::waiting),"a level look finds the wall ahead at any rise or fall, and only when asked");
        if(result==Result::ready)check(output.approach==c.velocity && output.measured.velocity==c.velocity,"the response keeps the measured approach");
        check(fixture.calls==fixture.pops && fixture.calls==fixture.frees,"a level look releases every native result");
    }
    prepared_scope_away=.4f;prepared_scope_velocity={0,0,-10};
}
void clearance_batch_checks() {
    using Batch=surface_probe::ClearanceBatch<SurfaceGeometryContext>;
    using State=Batch::State;
    const auto same=[](const SurfaceGeometryContext& a,const SurfaceGeometryContext& b,std::uint64_t)noexcept {
        return a==b;
    };
    std::array<surface_probe::Segment,72> rays{};
    for(std::size_t i=0;i<rays.size();++i) {
        const auto x=static_cast<float>(i);
        rays[i]={{x,3,0},{x+.1f,3.1f,0}};
    }
    for(unsigned allowance:{1u,2u,8u,32u,64u})for(bool self:{false,true}) {
        Fixture f;f.anchor=true;f.first=0;f.self=f.native_self=self;
        auto request=rays;
        Batch batch;check(batch.begin(f.live,request,f.time,f.time+150),"complete footprint begins once");
        request[0].end=request[0].start;
        unsigned turns{};
        while(batch.state()==State::pending) {
            body_query::Budget budget{64-allowance};
            const auto before=f.calls;
            const auto state=batch.advance(f.api(),f.live,budget,same);
            check(f.calls-before<=allowance,"each continuation respects the shared native cast budget");
            check((state==State::clear)==(batch.completed()==72),"partial footprint never grants clearance");
            check(++turns<=74,"bounded footprint makes progress without resetting exclusions");
        }
        check(batch.state()==State::clear && batch.completed()==72,"all rays complete");
        check(f.anchor_segments[0].start==rays[0].start && f.anchor_segments[0].end==rays[0].end,
              "caller mutation cannot change the retained footprint");
        check(f.calls==72+unsigned(self),"self exclusion survives the tick boundary without duplicate casts");
        check(f.calls==f.pops && f.calls==f.frees,"every counted query cleans native results");
        body_query::Budget full{64};
        check(batch.advance(f.api(),f.live,full,same)==State::clear,"completed read revalidates without native casts");
        f.no_context=true;
        check(batch.advance(f.api(),f.live,full,same)==State::rejected,"completed result loses authority with its context");
    }
    {
        Fixture f;f.anchor=true;f.first=0;f.self=f.native_self=true;
        Batch batch;check(batch.begin(f.live,rays,f.time,f.time+150),"logical ray budget begins");
        body_query::Budget budget;unsigned remaining=3;
        check(batch.advance(f.api(),f.live,budget,same,nullptr,&remaining)==State::pending &&
              batch.completed()==3 && remaining==0 && budget.used==4,
              "logical rays and native self retries spend independent shared budgets");
        const auto calls=f.calls;
        check(batch.advance(f.api(),f.live,budget,same,nullptr,&remaining)==State::pending && f.calls==calls,
              "exhausted logical ray budget cannot cast despite remaining native allowance");
    }
    // Failure on either side of the 64-cast boundary cannot become a partial success.
    for(unsigned blocked=1;blocked<=72;++blocked) {
        Fixture f;f.anchor=true;f.first=0;f.anchor_block_at=blocked;
        Batch batch;check(batch.begin(f.live,rays,f.time,f.time+150),"blocked transaction begins");
        body_query::Budget budget;
        auto state=batch.advance(f.api(),f.live,budget,same);
        if(state==State::pending){budget={};state=batch.advance(f.api(),f.live,budget,same);}
        check(state==State::rejected && batch.completed()==blocked-1,"every obstructed ray rejects the whole footprint");
        check(f.calls==blocked && f.calls==f.pops && f.calls==f.frees,"rejection stops without leaked results");
    }
    for(unsigned fault=0;fault<8;++fault) {
        Fixture f;f.anchor=true;f.first=0;f.self=f.native_self=true;
        Batch batch;check(batch.begin(f.live,rays,f.time,f.time+150),"retained self transaction begins");
        body_query::Budget budget{63};
        check(batch.advance(f.api(),f.live,budget,same)==State::pending && batch.completed()==0,
              "budget ending after self discovery retains the unfinished ray");
        const auto before=f.calls;
        if(fault==0)f.world_owner.generation++;
        if(fault==1)f.live.world_generation++;
        if(fault==2)f.live.self_generation++;
        if(fault==3)f.time+=150;
        if(fault==4)f.time--;
        if(fault==5)f.live.owner[1]++;
        if(fault==6)f.foreign_component=true;
        if(fault==7)f.live.self_binding[0]++;
        budget={};
        check(batch.advance(f.api(),f.live,budget,same)==State::rejected && f.calls==before,
              "expired or replaced request/exclusion cannot resume");
    }
    for(unsigned fault=0;fault<5;++fault) {
        Fixture f;f.anchor=true;f.first=0;
        if(fault==0)f.throw_query=true;
        if(fault==1)f.throw_pop=true;
        if(fault==2)f.throw_free=true;
        if(fault==3)f.malformed_empty=true;
        if(fault==4)f.delay=150;
        Batch batch;check(batch.begin(f.live,rays,f.time,f.time+150),"native failure begins");
        body_query::Budget budget;
        check(batch.advance(f.api(),f.live,budget,same)==State::rejected,"native failure or overdue return rejects");
        check(budget.used==1 && f.calls==1 && f.pops==1 && f.frees==1,"failed native call still spends budget and cleans");
    }
    {
        Fixture f;f.anchor=true;f.first=0;f.self=f.native_self=true;f.delay=150;
        Batch batch;check(batch.begin(f.live,rays,f.time,f.time+150),"deadline across self retry begins");
        body_query::Budget budget;
        check(batch.advance(f.api(),f.live,budget,same)==State::rejected && f.calls==1,
              "no additional self retry after the original deadline");
    }
    for(unsigned fault=0;fault<6;++fault) {
        Fixture f;Batch batch;auto invalid=rays;std::uint64_t deadline=f.time+150;
        if(fault==0)invalid[71].end=invalid[71].start;
        if(fault==1)invalid[71].end[0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==2)invalid[71].start[1]=100001;
        if(fault==3)deadline=f.time;
        if(fault==4)deadline++;
        const auto request=fault==5?std::span<const surface_probe::Segment>{}:std::span<const surface_probe::Segment>{invalid};
        check(!batch.begin(f.live,request,f.time,deadline) && f.calls==0,"invalid full request refuses before any query");
        batch.cancel();check(batch.state()==State::empty && batch.completed()==0,"cancel revokes retained state");
    }
}
int main() {
    generic_patch_checks();
    prepared_contact_checks();
    prepared_motion_bridge_checks();
    near_wall_checks();
    touched_wall_checks();
    level_probe_checks();
    clearance_batch_checks();
    vert_runtime_scene_checks();
    { Fixture f;f.allow_world_owner=f.unknown=f.self=f.native_self=true;f.contact_ready=false;
      check(!f.query_motion().valid && f.calls==1 && f.vector_reads==0,
          "unavailable contact API never reads even authenticated self position or normal arrays"); }
    // Captured zero-fraction local component points are stable but are not
    // positions on the ray. Only authenticated owner exclusions may use them.
    for(const auto offset:{SurfaceGeometryVector{.01737f,-.0082442f,-.05158f},
                          SurfaceGeometryVector{.00629f,-.03169184f,-.21048f}})for(unsigned fault=0;fault<7;++fault) {
        Fixture f;f.wall=f.allow_world_owner=f.unknown=f.self=f.native_self=true;f.wall_normal={-1,0,0};
        f.zero_fraction=true;f.self_position_offset=offset;
        if(fault==1)f.foreign_component=true;
        if(fault==2)f.changing_component=true;
        if(fault==3)f.self_vector_fault=3;
        if(fault==4)f.self_vector_fault=5;
        if(fault==5)f.zero_fraction=false;
        if(fault==6)f.bad_position=true;
        const auto result=query_vert_patch(f.api(),f.live,f.wall_point,f.wall_normal,.5f);
        check(result.valid==(fault==0),"only stable authenticated zero-fraction self is excluded; world ray geometry remains strict");
        if(result.valid)check(result.center().body.index<100 && result.center().query_normal==f.wall_normal,
            "excluded overlap point never becomes destination position or orientation");
        check(f.calls==f.pops && f.calls==f.frees,"zero-fraction exclusion releases all native results");
    }
    for(unsigned vector_fault=1;vector_fault<=5;++vector_fault)for(unsigned fault=0;fault<8;++fault) {
        Fixture f;f.wall=f.allow_world_owner=f.unknown=f.self=f.native_self=true;f.wall_normal={-1,0,0};
        f.self_vector_fault=vector_fault;
        if(fault==1)f.foreign_component=true;
        if(fault==2)f.changing_component=true;
        if(fault==3)f.reject_component_at=3;
        if(fault==4)f.bad_normal=true;
        if(fault==5)f.bad_position=true;
        if(fault==6)f.bad_fraction=true;
        if(fault==7)f.contact_ready=false;
        SurfaceGeometryTrace trace;
        const auto result=query_vert_patch(f.api(),f.live,f.wall_point,f.wall_normal,.5f,&trace);
        check(result.valid==(fault==0 && vector_fault!=3 && vector_fault!=5),
            "only authenticated self with a valid native position skips normal validation; actual world surfaces remain strict");
        if(result.valid)check(result.center().body.index<100 && result.center().query_normal==f.wall_normal && f.calls>=10,
            "self vectors never supply landing geometry; native exclusion must query the actual surface");
#if defined(DINGOSDK_DEV_TOOLS)
        if(fault==0 && (vector_fault==3 || vector_fault==5))
            check(std::string_view(trace.self_position_reason)==(vector_fault==3?"nonfinite":"element_read") &&
                !trace.self_position_known,"self query retains the exact failing reader stage without publishing a point");
        if(fault==5 && vector_fault!=3 && vector_fault!=5)
            check(std::string_view(trace.self_position_reason)=="ray_residual" && trace.self_position_known &&
                trace.self_position_residual>.0004,"self query reports the original finite point mismatch without accepting it");
#endif
        check(f.calls==f.pops && f.calls==f.frees,"self exclusion and malformed hits release every original query");
    }
    { Fixture f;f.wall=f.allow_world_owner=f.unknown=true;f.wall_normal={-1,0,0};
      check(query_vert_patch(f.api(),f.live,f.wall_point,f.wall_normal,.5f).valid,
          "vertical lip patch is geometric evidence; curvature and native riding must separately admit takeoff"); }
    for(float radius:{2.f,4.f,8.f})for(float angle:{.4f,.9f,1.3f})for(float yaw:{0.f,.7f,2.f})for(bool split:{false,true}) {
        Fixture f;f.allow_world_owner=f.unknown=true;f.curve_radius=radius;f.curve_yaw=yaw;
        f.curve_origin={13.f,-5.f,7.f};f.partitioned_wall=split;f.partition_owner_change=split?1u:0u;
        const SurfaceGeometryVector point{13+radius*std::sin(angle)*std::cos(yaw),-5+radius*(1-std::cos(angle)),7+radius*std::sin(angle)*std::sin(yaw)};
        const SurfaceGeometryVector normal{-std::sin(angle)*std::cos(yaw),std::cos(angle),-std::sin(angle)*std::sin(yaw)};
        const auto p=query_vert_patch(f.api(),f.live,point,normal,.5f);
        check(p.valid,"cylindrical quarterpipe supports curved footprint across independent static shapes");
        check(surface_geometry_detail::dot(p.center().query_normal,normal)>.999f,"native measured ramp normal is rotation invariant");
        f.missing_ground_shape=split?2u:1u;
        check(!query_vert_patch(f.api(),f.live,point,normal,.5f).valid,"interrupted transition rejects instead of bridging a hole");
    }
    for(unsigned failure=0;failure<5;++failure) {
        Fixture f;f.anchor=true;f.first=0;
        if(failure==1)f.anchor_block_at=6;
        if(failure==2)f.malformed_empty=true;
        if(failure==3)f.wrong_world=true;
        if(failure==4)f.changed_context=true;
        const auto context=f.live;
        check(query_vert_clearance(f.api(),context,{0,3,0},{6,2,0},9.81f,.5f)==(failure==0),
            "trajectory clearance rejects obstruction, malformed query, world replacement and stale context");
    }

    for(float yaw:{0.f,.8f,2.4f})for(float shift:{0.f,1000.f})for(unsigned failure=0;failure<5;++failure) {
        Fixture f;f.anchor=true;f.first=0;
        if(failure==1)f.anchor_block_at=17;
        if(failure==2)f.changed_context=true;
        const SurfaceGeometryVector direction=failure==3?SurfaceGeometryVector{}:
            SurfaceGeometryVector{std::cos(yaw),0,std::sin(yaw)};
        const float gravity=failure==4?0.f:9.81f;
        const auto context=f.live;
        check(query_vert_clearance(f.api(),context,{shift,3,-shift},{0,0,0},gravity,.2f,direction)==(failure==0),
            "apex clearance uses measured gravity and valid heading; obstruction, owner loss and zero rays still reject");
        if(!failure)check(vert_math::length(vert_math::sub(f.anchor_segments[1].start,
            {shift+.3f*std::sin(yaw),3.15f,-shift-.3f*std::cos(yaw)}))<.0001f,
            "apex footprint rotates and translates with its measured travel direction");
        check(f.calls==f.pops && f.calls==f.frees,"apex clearance retains every native result lifecycle");
    }

    for(bool wall:{false,true}) {
        Fixture f;f.allow_world_owner=f.unknown=f.independent_bodies=f.mixed_owner_kinds=true;
        f.partitioned_wall=wall;f.partitioned_ground=!wall;
        f.piece_normal_scale=.992f; // Within the existing native vector-reader tolerance.
        const auto sample=wall?f.query_wall():f.query();
        check(sample.valid && sample.adjacent_shape_count==4,
            "coplanar separately owned static pieces qualify without sharing the center body");
        f.dynamic_piece=sample.adjacent_shapes[2].index;
        check(!revalidate_surface_geometry(f.api(),f.live,sample),
            "a previously static witness becoming dynamic invalidates the retained patch");
    }
    for(bool wall:{false,true})for(unsigned fault=0;fault<9;++fault) {
        Fixture f;f.allow_world_owner=f.unknown=f.independent_bodies=f.mixed_owner_kinds=true;
        f.partitioned_wall=wall;f.partitioned_ground=!wall;
        if(fault==0)f.contact_ready=false;
        if(fault==1)f.missing_normal=true;
        if(fault==2)f.bad_normal=true;
        if(fault==3)f.bad_position=true;
        if(fault>=4 && fault<=6)f.piece_normal_fault=fault-3;
        if(fault==7)f.dynamic_piece=2;
        if(fault==8){f.upper_gap=true;f.missing_ground_shape=4;}
        check(!(wall?f.query_wall():f.query()).valid,
            "independent pieces need actual facing coplanar normals, complete static ownership and no missing rays");
    }
    for(bool independent:{false,true})for(bool entity_owner:{false,true})for(unsigned orientation=0;orientation<32;++orientation) {
        Fixture f;f.partitioned_ground=f.allow_world_owner=true;f.unknown=!entity_owner;
        f.independent_bodies=f.mixed_owner_kinds=independent;
        if(entity_owner){f.world_owner.kind=1;f.world_owner.value=20;}
        f.ground_yaw=static_cast<float>(orientation)*.19634954f;
        const float cosine=std::cos(f.ground_yaw),sine=std::sin(f.ground_yaw);
        const auto shift=static_cast<float>(orientation)-16.f;
        f.ground_origin={shift*431.f,shift*2.f,-shift*317.f};
        // Alternate flat ground and the same rotated ramp.
        if(orientation%2){f.sx=.3f*cosine;f.sz=-.3f*sine;}
        auto request=f.request();
        const auto transform=[&](SurfaceGeometryVector value) {
            return SurfaceGeometryVector{f.ground_origin[0]+cosine*value[0]+sine*value[2],
                f.ground_origin[1]+value[1],f.ground_origin[2]-sine*value[0]+cosine*value[2]};
        };
        for(auto& segment:request.segments){segment.start=transform(segment.start);segment.end=transform(segment.end);}
        const auto query=[&]{return query_surface_geometry(f.api(),f.live,request);};
        const auto sample=query();
        check(sample.valid && sample.body==SurfaceGeometryBody{7,1,9} && sample.adjacent_shape_count==4,
            "ground-height patch spans authenticated child shapes under translation/yaw and ramp slope");
        if(independent)for(const auto& owner:sample.adjacent_world_owners)
            check(owner.value && owner!=sample.world_owner,"independent floor pieces retain their own complete owner stamps");
        auto expected=SurfaceGeometryVector{-f.sx,1,-f.sz};
        check(surface_geometry_detail::unit(expected) && surface_geometry_detail::dot(expected,sample.query_normal)>.999f &&
            std::abs(sample.point[1]-f.ground_origin[1])<.001f,
            "partitioned ground preserves the measured center height and plane normal");
        for(const auto shape:sample.adjacent_shapes) {
            f.rejected_partition_shape=shape.index;
            check(!revalidate_surface_geometry(f.api(),f.live,sample),"ground revalidation retains every child-shape incarnation");
            f.rejected_partition_shape=0;f.missing_ground_shape=shape.index;
            check(!query().valid,"ground-height seams cannot bridge a missing support ray");
        }
        f.missing_ground_shape=0;
        for(unsigned change=1;change<=7;++change) {
            f.partition_owner_change=change;
            check(!revalidate_surface_geometry(f.api(),f.live,sample),
                "ground seam reuse requires each complete unchanged static body/owner stamp");
            check(query().valid==(change<=5 || (change==7 && !entity_owner && !independent)),
                "fresh ground can independently qualify changed static pieces but mismatched entity proof still rejects");
        }
        f.partition_owner_change=0;f.fold=true;
        check(!query().valid,"child-shape ground corners cannot fabricate a planar height patch");
        f.fold=false;
        auto ordinary=f.api();ordinary.static_world_owner=nullptr;
        check(!query_surface_geometry(ordinary,f.live,request).valid &&
            !revalidate_surface_geometry(ordinary,f.live,sample),"ordinary ground camera queries cannot borrow static seam authority");
        check(f.calls==f.pops && f.calls==f.frees,"partitioned ground releases all native result storage on rejection and success");
    }
    // Map meshes may partition one static body into coplanar child shapes.
    // Exercise every side of the patch independently of world origin/yaw.
    for(bool independent:{false,true})for(bool entity_owner:{false,true})for(unsigned orientation=0;orientation<32;++orientation) {
        Fixture f;f.partitioned_wall=f.allow_world_owner=true;f.unknown=!entity_owner;
        f.independent_bodies=f.mixed_owner_kinds=independent;
        if(entity_owner){f.world_owner.kind=1;f.world_owner.value=20;}
        const auto angle=static_cast<float>(orientation)*.19634954f;
        f.wall_normal={std::sin(angle),0,std::cos(angle)};
        const auto shift=static_cast<float>(orientation)-16.f;
        f.wall_point={shift*431.f,shift*2.f,-shift*317.f};
        const auto sample=f.query_wall();
        check(sample.valid && sample.body==SurfaceGeometryBody{7,1,9} && sample.adjacent_shape_count==4,
            "coplanar child-shape seams retain the exact center and all four neighbors under translation/yaw");
        check(sample.world_owner==f.world_owner && revalidate_surface_geometry(f.api(),f.live,sample),
            "each contributing shape proves its own full static body and owner incarnation");
        if(independent)for(const auto& owner:sample.adjacent_world_owners)
            check(owner.value && owner!=sample.world_owner,"independent wall pieces retain their own complete owner stamps");
        for(const auto shape:sample.adjacent_shapes) {
            f.rejected_partition_shape=shape.index;
            check(!revalidate_surface_geometry(f.api(),f.live,sample),
                "removing any contributing shape invalidates an otherwise unchanged center");
        }
        f.rejected_partition_shape=0;
        for(unsigned change=1;change<=7;++change) {
            f.partition_owner_change=change;
            check(!revalidate_surface_geometry(f.api(),f.live,sample),
                "neighbor body/owner replacement invalidates retained geometry");
            check(f.query_wall().valid==(change<=5 || (change==7 && !entity_owner && !independent)),
                "fresh coplanar wall pieces need independently valid stamps, not an identical owner");
        }
        f.partition_owner_change=0;
        auto corrupt=sample;corrupt.adjacent_shape_count=5;
        check(!revalidate_surface_geometry(f.api(),f.live,corrupt),"malformed child-shape count rejects safely");
        f.time+=151;
        check(!revalidate_surface_geometry(f.api(),f.live,sample),"partitioned geometry keeps the original freshness lease");
    }
    for(unsigned fault=0;fault<8;++fault) {
        Fixture f;f.partitioned_wall=f.allow_world_owner=f.unknown=true;
        if(fault==0)f.wall_half_width=.3f;
        if(fault==1)f.wall_half_height=.4f;
        if(fault==2)f.corner_slope=.12f;
        if(fault==3)f.corner_slope=-.12f;
        if(fault==4)f.nearby_obstruction=true;
        if(fault==5)f.reject_world_owner=true;
        if(fault==6)f.changing_world_owner=true;
        if(fault==7)f.allow_world_owner=false;
        check(!f.query_wall().valid,"child seams cannot bypass patch width/height/corners/nearest-hit or static owner checks");
    }
    { Fixture f;f.partitioned_wall=f.allow_world_owner=f.unknown=true;
      check(f.query_motion().valid,"forward native motion corroborates the same authenticated child-shape wall"); }
    // Eligible static geometry cannot depend on whether the game's camera
    // happens to query its category. Both native static owner forms qualify.
    for(bool entity_owner:{false,true})for(unsigned bit=0;bit<32;++bit) {
        for(unsigned route=0;route<3;++route) {
            Fixture f;f.query_categories=std::uint32_t{1}<<bit;f.allow_world_owner=true;
            f.unknown=!entity_owner;
            if(entity_owner){f.world_owner.kind=1;f.world_owner.value=20;}
            const auto hit=route==0?f.query_wall():route==1?f.query_motion():f.query();
            check(hit.valid,"all categorized static walls and clearance floors use the wallplant owner policy");
            check(hit.world_owner==f.world_owner,"category changes never discard static owner provenance");
            check(revalidate_surface_geometry(f.api(),f.live,hit),"every category retains live owner revalidation");
        }
    }
    for(unsigned route=0;route<3;++route) {
        Fixture f;f.query_categories=0;f.allow_world_owner=true;f.unknown=true;
        check(!(route==0?f.query_wall():route==1?f.query_motion():f.query()).valid,
              "uncategorized geometry is unavailable, never invented by all-category queries");
    }
    for(unsigned bit=0;bit<32;++bit) {
        Fixture f;f.query_categories=std::uint32_t{1}<<bit;
        check(f.query().valid==bool(f.query_categories&game::build::v20260929::park_editor::camera_query_filter),
              "ordinary surface callers preserve the camera query preset");
    }
    for(bool wall:{false,true})for(unsigned fault=0;fault<5;++fault) {
        Fixture f;f.allow_world_owner=true;f.unknown=true;f.self=true;f.native_self=true;
        if(fault==1)f.foreign_component=true;
        if(fault==2)f.changing_component=true;
        if(fault==3)f.reject_component_at=3;
        if(fault==4)f.reject_world_owner=true;
        check((wall?f.query_wall():f.query()).valid==(fault==0),
              "all-category corroboration excludes only revalidated local components and still requires a static wall");
    }
    // Deterministic generated local geometry: yaw, translation, slight wall
    // lean and tangential approach change together. No map IDs or triangle
    // indices are inputs to the production query.
    std::uint32_t random=0x51a11u;
    const auto fraction=[&] {
        random=1664525u*random+1013904223u;
        return static_cast<float>(random&0xffffu)/65535.f;
    };
    for(unsigned trial=0;trial<96;++trial) {
        const float angle=fraction()*6.283185307f;
        const float lean=(fraction()-.5f)*.16f;
        const float horizontal=std::sqrt(1.f-lean*lean);
        const SurfaceGeometryVector normal{std::sin(angle)*horizontal,lean,std::cos(angle)*horizontal};
        const SurfaceGeometryVector right{-std::cos(angle),0,std::sin(angle)};
        const SurfaceGeometryVector origin{(fraction()-.5f)*24000.f,(fraction()-.5f)*200.f,(fraction()-.5f)*24000.f};
        const auto point=[&](SurfaceGeometryVector local) {
            return SurfaceGeometryVector{origin[0]+std::cos(angle)*local[0]+std::sin(angle)*local[2],
                origin[1]+local[1],origin[2]-std::sin(angle)*local[0]+std::cos(angle)*local[2]};
        };
        for(float tangent:{-12.f,0.f,12.f}) {
            Fixture f;f.allow_world_owner=true;f.unknown=true;f.wall_point=origin;f.wall_normal=normal;
            f.explicit_contact_motion=true;
            for(unsigned axis=0;axis<3;++axis)f.contact_velocity[axis]=-10.f*normal[axis]+tangent*right[axis];
            const auto hit=f.query_wall();
            check(hit.valid,"equivalent broad walls remain eligible under generated world translations and yaw");
            check(surface_geometry_detail::dot(hit.query_normal,normal)>.995f,
                  "generated wall plane agrees with the native contact normal");
            check(hit.world_owner==f.world_owner && hit.queried_at==1000,
                  "transformed geometry preserves original owner and observation time");
        }
        for(unsigned obstruction=0;obstruction<5;++obstruction) {
            Fixture f;f.allow_world_owner=true;f.unknown=true;f.wall_point=origin;f.wall_normal=normal;
            if(obstruction==0)f.wall_half_width=.3f;
            if(obstruction==1)f.wall_half_height=.4f;
            if(obstruction==2)f.corner_slope=.12f;
            if(obstruction==3)f.corner_slope=-.12f;
            if(obstruction==4)f.nearby_obstruction=true;
            check(!f.query_wall().valid,
                  "transformed railings, short walls, concave/convex corners and nearer foreign shapes still reject");
        }
        {
            Fixture f;f.allow_world_owner=true;f.unknown=true;f.ground_origin=origin;
            auto request=f.request();
            for(auto& ray:request.segments){ray.start=point(ray.start);ray.end=point(ray.end);}
            const auto ground=query_surface_geometry(f.api(),f.live,request);
            check(ground.valid && std::abs(ground.point[1]-origin[1])<.001f,
                  "wall clearance floors remain eligible under the same map transform");
        }
        for(bool blocked:{false,true}) {
            Fixture f;f.allow_world_owner=true;f.unknown=true;f.wall_point=point({0,1.5f,0});
            f.wall_normal={std::sin(angle),0,std::cos(angle)};
            if(blocked)f.anchor_block_at=2;
            const std::array<SurfaceGeometryVector,1> supports{{{0,-.8f,0}}};
            const auto anchor=f.query_anchor(point({0,2.3f,.2f}),supports,supports[0]);
            check(anchor.valid!=blocked,"world transforms preserve anchor admission and real obstruction rejection");
            if(!blocked)check(std::abs(anchor.displacement-.50104f)<.003f,
                  "wall anchor displacement uses local geometry independently of the map origin");
        }
    }
    {
        Fixture f;const auto hit=f.query_motion();
        check(hit.valid,"motion query finds and corroborates a wall without a physics contact record");
        check(hit.query_normal[2]>.9999f && std::abs(hit.point[2])<.00001f,"motion query measures the wall plane");
        check(std::abs(f.wall_segments[0].end[2]-(.4f-10.f/30.f-.254f))<.00001f,
              "motion ray reach is observed step motion plus ten inches");
    }
    // An infinite broad wall must remain eligible at an oblique approach.
    // The former travel-aligned 24-inch offsets put one ray too far from the
    // wall to reach it during the bounded center-ray travel.
    for(float sideways:{-10.f,-5.f,5.f,10.f}) {
        Fixture f;const auto hit=f.query_motion({sideways,0,-10});
        check(hit.valid,"angled broad wall qualifies when the bounded center ray reaches it");
        check(hit.query_normal[2]>.9999f && std::abs(hit.point[2])<.00001f,
              "angled admission retains the measured wall plane, not the approach direction");
    }
    for(unsigned fault=0;fault<5;++fault) {
        Fixture f;
        if(fault==0)f.contact_ready=false;
        if(fault==1)f.missing_normal=true;
        if(fault==2)f.bad_normal=true;
        if(fault==3)f.reversed_normal=true;
        if(fault==4)f.bad_position=true;
        check(!f.query_motion({-5,0,-10}).valid,
              "motion admission requires fingerprinted, finite, facing, matching native hit vectors");
    }
    for(unsigned fault=0;fault<9;++fault) {
        Fixture f;
        if(fault==0)f.miss=true;
        if(fault==1)f.seam=true;
        if(fault==2)f.upper_gap=true;
        if(fault==3)f.changed_context=true;
        if(fault==4)f.bad_fraction=true;
        if(fault==5)f.wall_point[2]=-2;
        if(fault==6)f.wall_normal={0,1,0};
        if(fault==7)f.bad_body=true;
        if(fault==8)f.changed_owner=true;
        check(!f.query_motion().valid,"motion query refuses misses, narrow faces, changed owners and bad native data");
    }
    for(auto velocity:{SurfaceGeometryVector{},SurfaceGeometryVector{0,10,0},SurfaceGeometryVector{0,0,10}}) {
        Fixture f;check(!f.query_motion(velocity).valid,"stationary, vertical and departing movement cannot plant");
    }
    for(float seconds:{0.f,-1.f,.101f}) {
        Fixture f;check(!f.query_motion({0,0,-10},seconds).valid && f.calls==0,"invalid timestep cannot expand motion reach");
    }
    physics_query_context_checks();
    {
        namespace p=game::build::v20260929::physics_owner;
        using Handle=body_hit_identity::NativeHandle;
        constexpr std::uintptr_t base=0x140000000,entity=0x200000000,component=0x300000000,collection=0x400000000;
        const Handle owner{0x500000000,138,50331648};
        std::map<std::uintptr_t,std::vector<unsigned char>> memory;
        const auto put=[&]<class T>(std::uintptr_t at,const T& value) {
            auto& bytes=memory[at];bytes.resize(sizeof value);std::memcpy(bytes.data(),&value,sizeof value);
        };
        const auto reset=[&] {
            memory.clear();put(component,base+p::component_vtable);
            put(component+p::component_collection,collection);put(entity+p::entity_collection,collection);
            put(component+p::component_slot,std::uint8_t{5});
            put(collection+p::collection_entries+5*p::collection_entry_size,component);
            put(component+p::component_world,owner.world);put(component+p::component_owner_handle,owner);
        };
        unsigned reads{},reject_read{},currents{},reject_current{};
        const auto read=[&]<class T>(std::uintptr_t at,T& value) {
            if(++reads==reject_read)return false;
            const auto found=memory.find(at);
            if(found==memory.end() || found->second.size()!=sizeof value)return false;
            std::memcpy(&value,found->second.data(),sizeof value);return true;
        };
        const auto current=[&] {return ++currents!=reject_current;};
        const auto valid=[&] {reads=currents=0;return physics_component_owner::belongs_to(base,entity,component,owner,read,current);};
        reset();check(valid(),"native component requires matching entity collection, registry, world and owner handle");
        const auto total_reads=reads,total_currents=currents;
        for(unsigned i=1;i<=total_reads;++i) {reset();reject_read=i;check(!valid(),"every component proof read is required");}
        reject_read=0;
        for(unsigned i=1;i<=total_currents;++i) {reset();reject_current=i;check(!valid(),"component proof cannot outlive current local owner");}
        reject_current=0;
        for(unsigned failure=0;failure<8;++failure) {
            reset();
            switch(failure) {
            case 0:put(component,base+p::component_vtable+8);break;
            case 1:put(component+p::component_collection,collection+8);break;
            case 2:put(entity+p::entity_collection,collection+8);break;
            case 3:put(component+p::component_slot,std::uint8_t{6});break;
            case 4:put(collection+p::collection_entries+5*p::collection_entry_size,component+8);break;
            case 5:put(component+p::component_world,owner.world+8);break;
            case 6:put(component+p::component_owner_handle,Handle{owner.world,owner.index+1,owner.generation});break;
            case 7:put(component+p::component_owner_handle,Handle{owner.world,owner.index,owner.generation+1});break;
            }
            check(!valid(),"foreign or recycled component never authenticates as local");
        }
        reset();
        unsigned observations{};
        const auto recycled=[&] {
            if(++observations==2) {
                put(component+p::component_collection,collection+0x1000);
                put(entity+p::entity_collection,collection+0x1000);
                put(collection+0x1000+p::collection_entries+5*p::collection_entry_size,component);
            }
            return true;
        };
        check(!physics_component_owner::belongs_to(base,entity,component,owner,read,recycled),
              "two individually valid snapshots cannot hide component collection replacement");
        reset();
        for(auto address:{std::uintptr_t{},std::numeric_limits<std::uintptr_t>::max()}) {
            check(!physics_component_owner::belongs_to(address,entity,component,owner,read,current),"invalid image bounds reject");
            check(!physics_component_owner::belongs_to(base,address,component,owner,read,current),"invalid entity bounds reject");
            check(!physics_component_owner::belongs_to(base,entity,address,owner,read,current),"invalid component bounds reject");
        }
    }
    {
        namespace p=game::build::v20260929::physics_owner;
        namespace e=game::build::v20260929::engine;
        using Handle=body_hit_identity::NativeHandle;
        constexpr std::uintptr_t base=0x140000000,skater=0x200000000,board=0x210000000;
        constexpr std::uintptr_t skater_collection=0x220000000,board_collection=0x230000000;
        constexpr std::uintptr_t skater_component=0x240000000,board_component=0x250000000,physics=0x260000000;
        const Handle owner{0x500000000,139,50331648};
        std::map<std::uintptr_t,std::vector<unsigned char>> memory;
        const auto put=[&]<class T>(std::uintptr_t at,const T& value) {
            auto& bytes=memory[at];bytes.resize(sizeof value);std::memcpy(bytes.data(),&value,sizeof value);
        };
        const auto register_component=[&](std::uintptr_t entity,std::uintptr_t collection,std::uintptr_t value,std::uint8_t slot) {
            put(entity+p::entity_collection,collection);put(collection,entity);
            put(value+p::component_collection,collection);put(value+p::component_slot,slot);
            put(collection+p::collection_entries+std::uintptr_t(slot)*p::collection_entry_size,value);
        };
        const auto reset=[&] {
            memory.clear();put(skater,base+e::skater_entity_vtable);put(board,base+e::board_entity_vtable);
            put(skater_component,base+e::skater_component_vtable);put(board_component,base+e::board_component_vtable);
            put(skater+p::entity_context,std::uintptr_t{0x270000000});put(board+p::entity_context,std::uintptr_t{0x270000000});
            put(skater+p::skater_component,skater_component);put(skater_component+p::skater_board_component,board_component);
            put(board_component+p::board_skater_component,skater_component);
            register_component(skater,skater_collection,skater_component,4);
            register_component(board,board_collection,board_component,2);
            register_component(board,board_collection,physics,1);
            put(physics,base+p::component_vtable);put(physics+p::component_world,owner.world);
            put(physics+p::component_owner_handle,owner);
        };
        unsigned reads{},reject_read{},currents{},reject_current{};
        const auto read=[&]<class T>(std::uintptr_t at,T& value) {
            if(++reads==reject_read)return false;
            const auto found=memory.find(at);
            if(found==memory.end() || found->second.size()!=sizeof value)return false;
            std::memcpy(&value,found->second.data(),sizeof value);return true;
        };
        const auto current=[&] {return ++currents!=reject_current;};
        const auto valid=[&] {reads=currents=0;return physics_component_owner::belongs_to_board(base,skater,physics,owner,read,current);};
        reset();check(valid(),"separate local board physics requires reciprocal skater association and both registrations");
        check(!physics_component_owner::belongs_to(base,skater,physics,owner,read,current),
              "board component reproduces the former direct-skater-only ownership rejection");
        check(valid(),"board association remains valid after direct skater rejection");
        const auto total_reads=reads,total_currents=currents;
        for(unsigned i=1;i<=total_reads;++i) {reset();reject_read=i;check(!valid(),"every board association read is required");}
        reject_read=0;
        for(unsigned i=1;i<=total_currents;++i) {reset();reject_current=i;check(!valid(),"board association cannot outlive the local owner");}
        reject_current=0;reset();const auto original=memory;
        for(const auto& [address,bytes]:original) {
            reset();memory[address][0]^=0x80;
            check(!valid(),"foreign context, association, registration or recycled physics owner fails closed");
            (void)bytes;
        }
        reset();unsigned board_observations{};
        const auto changed=[&]<class T>(std::uintptr_t at,T& value) {
            if(at==skater+p::skater_component && ++board_observations==2)
                put(board_component+p::board_skater_component,skater_component+8);
            return read(at,value);
        };
        check(!physics_component_owner::belongs_to_board(base,skater,physics,owner,changed,current),
              "board reassociation between snapshots invalidates the exclusion");
        reset();check(!physics_component_owner::belongs_to_board(base,skater,physics+8,owner,read,current),
              "another nearby physics component is not the authenticated board component");
    }
    for(bool wall:{false,true}) {
        Fixture f;f.clock_step=1;
        const auto api=f.api();const auto admitted_at=api.now(api.user);
        const auto sample=wall?f.query_wall():f.query();
        check(sample.valid&&sample.queried_at>admitted_at,
            "native query may successfully stamp a later millisecond than its caller's admission clock");
        check(!sample.fresh_for(f.live,admitted_at),
            "reusing the pre-query clock reproduces the future-query rejection");
        const auto original_query_time=sample.queried_at;
        const auto original_frame_time=sample.context.native.sampled_at;
        const auto validated_at=api.now(api.user);
        check(sample.fresh_for(f.live,validated_at)&&revalidate_surface_geometry(api,f.live,sample),
            "actual post-query validation time admits the unchanged fresh native geometry");
        check(sample.queried_at==original_query_time&&sample.context.native.sampled_at==original_frame_time,
            "validation never renews either native query or original frame timestamp");
        f.clock_step=0;f.time=original_query_time-1;
        check(!sample.fresh_for(f.live,api.now(api.user)),"clock rollback still rejects future observations");
        f.time=original_frame_time+InputTiming::native_sample_lease_ms+1;
        check(!sample.fresh_for(f.live,api.now(api.user))&&!revalidate_surface_geometry(api,f.live,sample),
            "post-query publication cannot extend the original frame lease");
    }
    {
        Fixture f;f.clock_step=20;
        check(!f.query().valid,"a query that outlives original native authority fails rather than refreshing it");
    }
    {
        Fixture f; auto sample=f.query();
        check(sample.valid && f.calls==5,"flat floor requires five real intersections");
        check(sample.body==SurfaceGeometryBody{7,1,9} && sample.body_owner==20,"full body identity and exact owner");
        check(sample.point[1]==0 && sample.query_normal==SurfaceGeometryVector{0,1,0},"flat floor normal");
        check(sample.queried_at==1000 && sample.context==f.live,"original query timestamp and generations");
        check(revalidate_surface_geometry(f.api(),f.live,sample),"fresh callback revalidation");
        f.time=1150; check(revalidate_surface_geometry(f.api(),f.live,sample),"existing inclusive150ms lease");
        f.time=1151; check(!revalidate_surface_geometry(f.api(),f.live,sample),"stale query cannot renew");
        f.live.native.sampled_at=1151; ++f.live.native.physics_step;
        check(!revalidate_surface_geometry(f.api(),f.live,sample),"fresh physics cannot renew an old query");
        check(sample.queried_at==1000,"revalidation retains original query clock");
    }
    for (const auto slope : {std::array<float,2>{.5f,0},std::array<float,2>{0,-1},std::array<float,2>{2,1}}) {
        Fixture f; f.sx=slope[0]; f.sz=slope[1]; auto sample=f.query();
        check(sample.valid,"sloped ground is available, no vertical-face rejection copied");
        auto normal=SurfaceGeometryVector{-f.sx,1,-f.sz};
        check(surface_geometry_detail::unit(normal),"slope fixture unit vector");
        check(surface_geometry_detail::dot(normal,sample.query_normal)>.9999f,"slope independently computed from intersections");
    }
    { Fixture f; f.roof=true; const auto sample=f.query(); check(sample.valid && std::abs(sample.point[1]-1)<.00001f,"nearer roof wins over lower ground"); }
    for (unsigned failure=0;failure<16;++failure) {
        Fixture f;
        switch(failure) {
        case 0:f.miss=true;break; case 1:f.unknown=true;break; case 2:f.seam=true;break;
        case 3:f.fold=true;break; case 4:f.edge=true;break; case 5:f.bad_fraction=true;break;
        case 6:f.bad_data=true;break; case 7:f.wrong_world=true;break; case 8:f.overflow=true;break;
        case 9:f.bad_body=true;break; case 10:f.changed_owner=true;break;
        case 11:f.changed_context=true;break; case 12:f.throw_query=true;break;
        case 13:f.read_fail=true;break; case 14:f.throw_pop=true;break; case 15:f.throw_free=true;break;
        }
        check(!f.query().valid,"miss/unknown/seam/fold/edge/corruption/changed context cannot fabricate plane");
    }
    { Fixture f; f.self=true; check(f.query().valid && f.calls==6,"fresh exact self body excluded natively once"); }
    { Fixture f; f.many_self=true; check(!f.query().valid && f.calls==9,"self exclusion bounded to eight exact shapes"); }
    {
        Fixture f;f.unknown=true;f.allow_world_owner=true;
        const auto sample=f.query();
        check(sample.valid && sample.body_owner==0 && sample.world_owner==f.world_owner,
            "verified non-ECS world geometry retains its full owner stamp without inventing an entity ID");
        check(revalidate_surface_geometry(f.api(),f.live,sample),"unchanged static world owner revalidates");
        for(unsigned change=0;change<6;++change) {
            const auto original=f.world_owner;
            switch(change) {
            case 0:++f.world_owner.index;break;case 1:++f.world_owner.generation;break;
            case 2:++f.world_owner.kind;break;case 3:++f.world_owner.value;break;
            case 4:++f.world_owner.body.generation;break;case 5:++f.world_owner.store;break;
            }
            check(!revalidate_surface_geometry(f.api(),f.live,sample),"world owner/body incarnation changes revoke geometry");
            f.world_owner=original;
        }
        auto ordinary=f.api();ordinary.static_world_owner=nullptr;
        check(!revalidate_surface_geometry(ordinary,f.live,sample),"world-owner opt-in cannot escape to ordinary surface consumers");
    }
    {
        Fixture f;f.allow_world_owner=true;f.world_owner.kind=1;f.world_owner.value=20;
        const auto sample=f.query_wall();
        check(sample.valid && sample.body_owner==20 && sample.world_owner==f.world_owner,
            "entity-owned static wall retains the independently matched native owner stamp");
        check(revalidate_surface_geometry(f.api(),f.live,sample),
            "unchanged entity and static body owner revalidate together");
        for(unsigned change=0;change<8;++change) {
            const auto original=f.world_owner;
            switch(change) {
            case 0:++f.world_owner.index;break;case 1:++f.world_owner.generation;break;
            case 2:f.world_owner.kind=0;break;case 3:++f.world_owner.value;break;
            case 4:++f.world_owner.body.generation;break;case 5:++f.world_owner.store;break;
            case 6:f.reject_world_owner=true;break;case 7:f.changed_owner=true;break;
            }
            check(!revalidate_surface_geometry(f.api(),f.live,sample),
                "entity static motion owner and generation changes revoke wall geometry");
            f.world_owner=original;f.reject_world_owner=f.changed_owner=false;
        }
        auto ordinary=f.api();ordinary.static_world_owner=nullptr;
        check(!revalidate_surface_geometry(ordinary,f.live,sample),
            "static entity proof cannot escape into an ordinary entity-only query");

    }
    for(unsigned fault=0;fault<5;++fault) {
        Fixture f;f.allow_world_owner=true;f.world_owner.kind=1;f.world_owner.value=20;
        switch(fault) {
        case 0:f.reject_world_owner=true;break;
        case 1:f.world_owner.kind=0;break;
        case 2:f.world_owner.value=21;break;
        case 3:f.changing_world_owner=true;break;
        case 4:f.world_owner.value=0;break;
        }
        check(!f.query_wall().valid,
            "entity ID alone cannot bypass moving unknown mismatched or recycled static ownership");
    }
    { Fixture f;f.unknown=true;f.allow_world_owner=true;f.reject_world_owner=true;
      check(!f.query().valid,"unknown or moving owner remains rejected"); }
    { Fixture f;f.unknown=true;f.allow_world_owner=true;f.changing_world_owner=true;
      check(!f.query().valid,"world owner changing during the query is rejected"); }
    { Fixture f;f.unknown=true;f.allow_world_owner=true;
      check(f.query_wall().valid,"verified non-ECS wall supports the same broad geometry query"); }
    for(unsigned failure=0;failure<5;++failure) {
        Fixture f;f.unknown=true;f.allow_world_owner=true;
        const char* expected{};
        switch(failure) {
        case 0:f.reject_shape_at=3;expected="shape_changed_after_entity";break;
        case 1:f.context_failure_after_owners=1;expected="owner_context_changed";break;
        case 2:f.reject_owner_at=2;expected="static_owner_reader_again";break;
        case 3:f.changing_world_owner=true;expected="static_owner_stamp_changed";break;
        case 4:f.context_failure_after_owners=2;expected="static_owner_context_changed";break;
        }
        SurfaceGeometryTrace trace;
        const auto sample=query_surface_geometry(f.api(),f.live,f.request(),&trace);
        check(!sample.valid && std::strcmp(trace.reason,expected)==0,"diagnostic distinguishes shape, owner stamp, owner reader and context failures");
        check(f.calls==1&&f.pops==1&&f.frees==1,"diagnostic never retries query or changes cleanup");
        if(failure==1||failure==4)check(std::strcmp(trace.context_reason,"fixture_frame_lock_busy")==0,"callback failure copied without another context read");
        else check(std::strcmp(trace.context_reason,"fixture_frame_lock_busy")!=0,"owner failure does not borrow stale callback failure reason");
    }
    {Fixture f;f.time=1151;SurfaceGeometryTrace trace;
     check(!query_surface_geometry(f.api(),f.live,f.request(),&trace).valid&&
         std::strcmp(trace.context_reason,"query_context_stale")==0&&f.calls==0,"wrapper freshness rejection is not mislabeled as callback failure");}
    {Fixture f;auto api=f.api();api.surface.world=[](std::uintptr_t){return std::uintptr_t{8};};SurfaceGeometryTrace trace;
     check(!query_surface_geometry(api,f.live,f.request(),&trace).valid&&
         std::strcmp(trace.context_reason,"query_world_changed")==0&&f.calls==0,"wrapper world rejection is not mislabeled as callback failure");}
    for (unsigned failure=0;failure<12;++failure) {
        Fixture f; auto sample=f.query();
        switch(failure) {
        case 0:++f.live.native.generations.owner;break; case 1:++f.live.world_generation;break;
        case 2:++f.generation;break; case 3:++f.live.self_generation;break;
        case 4:++f.live.native.generations.contact;break; case 5:++f.live.native.airborne_episode;break;
        case 6:++f.live.native.air_departure;break; case 7:f.no_context=true;break;
        case 8:++f.live.world;break; case 9:++f.live.owner[1];break;
        case 10:++f.live.native.generations.action;break; case 11:++f.live.self_entity;break;
        }
        check(!revalidate_surface_geometry(f.api(),f.live,sample),"world/owner/body/self/flight/contact replacement revokes");
    }
    for (unsigned failure=0;failure<5;++failure) {
        Fixture f; auto request=f.request();
        if (failure==0) for(auto& s:request.segments) s.start[2]=s.end[2]=0;
        if (failure==1) request.segments[2].start[0]=std::numeric_limits<float>::infinity();
        if (failure==2) std::swap(request.segments[0].start,request.segments[0].end);
        if (failure==3) request.segments[0].end[1]=-30;
        if (failure==4) request.segments[4].start[2]=request.segments[4].end[2]=3;
        check(!query_surface_geometry(f.api(),f.live,request).valid,"collinear/nonfinite/reversed/unbounded rays unavailable");
        check(f.calls==f.pops && f.calls==f.frees,"invalid footprint releases all allocated scopes");
    }
    { Fixture f; f.delay=31; check(!f.query().valid,"query work cannot renew native/query lease"); }
    { Fixture f; f.delay=10; const auto sample=f.query(); check(sample.valid && sample.queried_at==1000 && f.time==1050,"all query work spends original query lease"); }
    { Fixture f; f.live.phase=SurfaceGeometryPhase::client; check(f.query().valid,"qualified client callback also supported"); }
    { Fixture f; f.no_context=true; check(!f.query().valid && f.calls==0,"no calls from unqualified callback"); }
    { Fixture f; f.live.phase=SurfaceGeometryPhase::unavailable; check(!f.query().valid && f.calls==0,"wrong phase fails closed"); }
    { Fixture f; auto api=f.api(); api.surface.ready=false; check(!query_surface_geometry(api,f.live,f.request()).valid && f.calls==0,"unknown collision API unavailable"); }
    { Fixture f; auto api=f.api(); ++api.base; check(!query_surface_geometry(api,f.live,f.request()).valid && f.calls==0,"API build owner mismatch is not callable"); }
    // Geometry corroborates an independently supplied contact. These fixtures
    // exercise actual production casts; a query hit is never contact evidence.
    for (const auto normal : {SurfaceGeometryVector{0,0,1},SurfaceGeometryVector{1,0,0},
                              SurfaceGeometryVector{-.6f,0,.8f},SurfaceGeometryVector{0,0,-1}}) {
        Fixture f; f.wall_normal=normal;
        const auto sample=f.query_wall();
        check(sample.valid && f.calls==5,"vertical walls at head-on and oblique headings need all five hits");
        check(sample.body==SurfaceGeometryBody{7,1,9} && sample.body_owner==20,"wall keeps exact collision body and owner");
        check(surface_geometry_detail::dot(sample.query_normal,normal)>.9999f,"measured wall normal retains contact orientation");
        check(sample.point==f.wall_point,"wall center agrees with real contact point");
        check(sample.context==f.live && sample.queried_at==1000,"wall preserves original context and clock");
        check(revalidate_surface_geometry(f.api(),f.live,sample),"wall can revalidate through existing native callback");
    }
    for (unsigned gap=0;gap<3;++gap) {
        Fixture f; f.upper_gap=gap!=1; f.lower_gap=gap!=0;
        check(!f.query_wall().valid,"thin rail or missing upper/lower face cannot corroborate broad wall");
    }
    { Fixture f; f.edge=true; check(!f.query_wall().valid,"wall edge missing a side sample rejects"); }
    { Fixture f; f.seam=true; check(!f.query_wall().valid,"wall seam cannot join different collision bodies"); }
    // Actual 2ce4 hardware: genuine AIR solver points precede the exact same
    // shape's measured plane. Reach is unchanged; only patch origin changes.
    { Fixture f;f.wall_point={130.50424f,1.556511f,-136.594f};
      const auto sample=f.query_wall({130.50424f,1.556511f,-136.49689f},f.wall_normal);
      check(sample.valid&&f.calls==5,"measured 97mm solver-to-plane offset admits same-shape broad patch");
      check(std::abs(sample.point[2]-f.wall_point[2])<.0001f,"published center is original ray plane, never synthetic solver plane"); }
    { Fixture f;f.wall_point={130.48776f,1.5352534f,-136.594f};
      check(!f.query_wall({130.48776f,1.5352534f,-136.46881f},f.wall_normal).valid&&f.calls==1,
          "measured earlier contact outside existing 100mm bracket still rejects"); }
    { Fixture f;f.wall_normal={-.6f,0,.8f};auto point=f.wall_point;
      for(unsigned axis=0;axis<3;++axis)point[axis]+=.09710693f*f.wall_normal[axis];
      const auto sample=f.query_wall(point,f.wall_normal);
      check(sample.valid&&f.calls==5,"oblique same-shape center establishes plane without wider reach");
      check(std::abs(surface_geometry_detail::dot(surface_geometry_detail::sub(sample.point,f.wall_point),f.wall_normal))<.00001f,
          "oblique patch remains on the measured plane"); }
    { Fixture f;auto point=f.wall_point;point[2]+=.1001f;
      check(!f.query_wall(point,f.wall_normal).valid,"nearby plane beyond original reach remains unavailable"); }
    // Actual ea89 AIR contact: the authenticated solver point is 324mm in
    // front of the same shape's plane; its original 30Hz step travels 346mm
    // inward. This query does not infer a collision from that travel.
    { Fixture f;f.wall_point={129.46672f,1.5966883f,-136.594f};
      f.explicit_contact_motion=true;f.contact_velocity={-4.8446026f,-1.2898192f,-10.376561f};
      f.contact_seconds=.03333333f;
      const SurfaceGeometryVector point{129.46672f,1.5966883f,-136.26971f};
      const auto sample=f.query_wall(point,f.wall_normal);
      check(sample.valid&&f.calls==5,"measured 324mm gap is corroborated inside original 346mm inward step");
      check(std::abs(sample.point[2]-f.wall_point[2])<.0001f,"native ray supplies actual plane, not velocity extrapolation");
      check(std::abs(f.wall_segments[0].end[2]-(point[2]-10.376561f*f.contact_seconds))<.00002f,
          "first ray reaches precisely measured normal travel without additive margin");
      check(std::abs(f.wall_segments[0].start[2]-(point[2]+.1f))<.00002f,"outward center bracket is unchanged");
      for(unsigned i=1;i<5;++i) {
          check(std::abs(f.wall_segments[i].start[2]-(f.wall_point[2]+.1f))<.00002f&&
              std::abs(f.wall_segments[i].end[2]-(f.wall_point[2]-.1f))<.00002f,
              "four broad-plane rays retain original tight bracket");
      }
    }
    { Fixture f;f.wall_normal={-.6f,0,.8f};f.explicit_contact_motion=true;
      // 10m/s toward the normal and 20m/s along the tangent.
      f.contact_velocity={22,0,4};auto point=f.wall_point;
      for(unsigned axis=0;axis<3;++axis)point[axis]+=.32f*f.wall_normal[axis];
      const auto sample=f.query_wall(point,f.wall_normal);
      check(sample.valid&&f.calls==5,"oblique inward travel corroborates the same measured plane");
      const float reach=-surface_geometry_detail::dot(surface_geometry_detail::sub(f.wall_segments[0].end,point),f.wall_normal);
      check(std::abs(reach-10.f*f.contact_seconds)<.00001f,"tangential speed never enlarges normal search");
    }
    for(float gap:{.346f,.40f}) {
        Fixture f;f.explicit_contact_motion=true;f.contact_velocity={0,0,-10.376561f};
        f.contact_seconds=.03333333f;auto point=f.wall_point;point[2]+=gap;
        check(!f.query_wall(point,f.wall_normal).valid&&f.calls==1,
            "wall beyond original inward step rejects without ray retry or margin expansion");
    }
    for(float seconds:{0.f,-.01f,.0009f,.1001f,std::numeric_limits<float>::infinity(),
                       std::numeric_limits<float>::quiet_NaN()}) {
        Fixture f;f.contact_seconds=seconds;
        check(!f.query_wall().valid&&f.calls==0,"invalid native step rejects before any native query");
    }
    for(auto velocity:{SurfaceGeometryVector{0,0,0},SurfaceGeometryVector{0,0,1},
                       SurfaceGeometryVector{1,0,0},SurfaceGeometryVector{0,0,-1000},
                       SurfaceGeometryVector{0,0,-std::numeric_limits<float>::infinity()},
                       SurfaceGeometryVector{std::numeric_limits<float>::quiet_NaN(),0,-10}}) {
        Fixture f;f.explicit_contact_motion=true;f.contact_velocity=velocity;
        check(!f.query_wall().valid&&f.calls==0,"non-inward, invalid or excessive query motion rejects before native calls");
    }
    { Fixture f;f.explicit_contact_motion=true;f.contact_velocity={0,0,-10.376561f};
      auto point=f.wall_point;point[2]+=.32429f;
      check(!f.query_wall(point,f.wall_normal,{7,2,9}).valid&&f.calls==1,
          "extended center search cannot substitute another shape"); }
    { Fixture f;f.explicit_contact_motion=true;f.contact_velocity={0,0,-10.376561f};
      f.upper_gap=true;auto point=f.wall_point;point[2]+=.32429f;
      check(!f.query_wall(point,f.wall_normal).valid,"native-step center reach still rejects missing broad wall geometry"); }
    { Fixture f; f.wall_normal={.02f,0,std::sqrt(1.f-.02f*.02f)};
      check(!f.query_wall(f.wall_point,{0,0,1}).valid,"contact normal and intersected plane must agree across broad patch"); }
    for (const auto normal : {SurfaceGeometryVector{0,1,0},SurfaceGeometryVector{0,-1,0},
                              SurfaceGeometryVector{0,.6f,.8f},SurfaceGeometryVector{0,0,.9f},
                              SurfaceGeometryVector{0,0,0},
                              SurfaceGeometryVector{0,0,std::numeric_limits<float>::infinity()},
                              SurfaceGeometryVector{0,0,std::numeric_limits<float>::quiet_NaN()}}) {
        Fixture f;
        check(!f.query_wall(f.wall_point,normal).valid && f.calls==0,"floor/ceiling/ramp/nonunit/invalid normal is rejected before native calls");
    }
    { Fixture f; auto point=f.wall_point; point[0]=std::numeric_limits<float>::quiet_NaN();
      check(!f.query_wall(point,f.wall_normal).valid && f.calls==0,"invalid real contact point is rejected before native calls"); }
    for (unsigned failure=0;failure<14;++failure) {
        Fixture f;
        switch(failure) {
        case 0:f.unknown=true;break; case 1:f.changed_owner=true;break;
        case 2:f.changed_context=true;break; case 3:f.bad_body=true;break;
        case 4:f.no_context=true;break; case 5:f.live.world_generation=0;break;
        case 6:f.live.owner[2]=0;break; case 7:f.time=1151;break;
        case 8:f.bad_fraction=true;break; case 9:f.read_fail=true;break;
        case 10:f.throw_query=true;break; case 11:f.throw_pop=true;break;
        case 12:f.throw_free=true;break; case 13:f.live.phase=SurfaceGeometryPhase::unavailable;break;
        }
        check(!f.query_wall().valid,"wall requires live context, stable owner/body, readable hits and complete cleanup");
    }
    for (const auto body : {SurfaceGeometryBody{8,1,9},SurfaceGeometryBody{7,2,9},
                           SurfaceGeometryBody{7,1,10},SurfaceGeometryBody{7,UINT32_MAX,9}}) {
        Fixture f;
        check(!f.query_wall(f.wall_point,f.wall_normal,body).valid,"wall geometry cannot substitute a different contacted body incarnation");
    }
    { Fixture f; f.delay=31; check(!f.query_wall().valid,"wall work cannot renew an expired native lease"); }
    { Fixture f; f.delay=10; const auto sample=f.query_wall();
      check(sample.valid && sample.queried_at==1000 && f.time==1050,"wall casts spend original query clock"); }
    { Fixture f; f.self=true; check(f.query_wall().valid && f.calls==6,"wall excludes exact local skater body before world contact"); }
    { Fixture f; f.many_self=true; check(!f.query_wall().valid && f.calls==9,"wall self-body exclusions remain bounded"); }
    {
        Fixture f;const auto anchor=f.query_anchor();
        check(anchor.valid&&anchor.checked_rays==4&&f.calls==4,"anchor checks outward, root, and every measured support ray");
        check(std::abs(anchor.target[2]-.70104f)<.000001f&&std::abs(anchor.displacement-.50104f)<.000001f,
              "reference wall offset and bounded root adjustment are distinct");
        check(std::abs(f.anchor_segments[0].start[2]-.005f)<.000001f,"outward clearance begins at existing plane tolerance");
        check(f.anchor_segments[1].start==SurfaceGeometryVector{0,1.5f,.2f}&&f.anchor_segments[1].end==anchor.target,
              "root ray checks actual proposed adjustment");
        check(f.anchor_segments[2].start==SurfaceGeometryVector{-.2f,1.8f,.2f}&&
              std::abs(f.anchor_segments[2].end[2]-anchor.target[2])<.000001f,
              "measured support translates by same root displacement without guessed extents");
    }
    for(unsigned ray=1;ray<=4;++ray) {
        Fixture f;f.anchor_block_at=ray;
        check(!f.query_anchor().valid&&f.calls==ray,"any obstacle including contacted shape blocks anchor without skipping");
    }
    {
        Fixture f;
        const SurfaceGeometryVector root{0,2.3f,.2f},board_offset{0,-.8f,0};
        const std::array<SurfaceGeometryVector,1> supports{board_offset};
        const auto anchor=f.query_anchor(root,supports,board_offset);
        check(anchor.valid&&anchor.checked_rays==3,"different entity and board heights retain three real clearance paths");
        check(std::abs(anchor.target[1]-root[1])<.000001f&&std::abs(anchor.displacement-.50104f)<.000001f,
              "placing the board outside the wall does not pull the entity down to the contact height");
        check(std::abs(f.anchor_segments[0].end[1]-1.5f)<.000001f&&
              std::abs(f.anchor_segments[1].end[1]-2.3f)<.000001f,
              "wall outward clearance ends at the board anchor while root clearance ends at the entity anchor");
        check(f.anchor_segments[2].end==f.anchor_segments[0].end,
              "measured board clearance reaches the same wall offset");
    }
    {
        Fixture f;const SurfaceGeometryVector root{0,1.5f,1.5f},offset{0,0,-.6f};
        const auto anchor=f.query_anchor(root,{},offset);
        check(anchor.valid&&std::abs(anchor.target[2]-1.30104f)<.000001f&&anchor.displacement<.2f,
              "forward board offset does not turn a small body adjustment into an excessive entity displacement");
        check(anchor.checked_rays==5&&f.anchor_segments[2].start==SurfaceGeometryVector{0,1.5f,.9f},
              "explicit board path is mandatory when absent from additional supports");
    }
    { Fixture f;f.anchor_block_at=3;
      check(!f.query_anchor({0,1.5f,1.5f},{},{0,0,-.6f}).valid,
            "an obstacle on the explicit board path rejects the entity translation"); }
    { Fixture f;
      check(!f.query_anchor({0,2.3f,-.01f},{},{0,-.8f,0}).valid&&f.calls==0,
            "measured origin conversion cannot expand the original displacement bound"); }
    { Fixture f;
      check(!f.query_anchor({0,1.5f,.2f},{},{0,std::numeric_limits<float>::quiet_NaN(),0}).valid&&f.calls==0,
            "nonfinite board origin cannot enable an anchor"); }
    {
        Fixture f;f.anchor=true;
        SurfaceGeometryTrace trace;
        const std::array<SurfaceGeometryVector,1> supports{{{0,0,0}}};
        const auto anchor=query_wallplant_anchor(f.api(),f.live,{7,1,f.generation},f.wall_point,f.wall_normal,
            {0,1.5f,-.01f},{0,0,0},supports,&trace);
        check(!anchor.valid&&trace.anchor_displacement>.70104f&&trace.anchor_root[2]==-.01f&&
              trace.anchor_body==trace.anchor_root&&std::abs(trace.anchor_target[2]-.70104f)<.000001f,
              "rejected adjustment retains same-call operands instead of zero diagnostic coordinates");
    }
    for(unsigned failure=0;failure<13;++failure) {
        Fixture f;
        switch(failure) {
        case 0:f.malformed_empty=true;break;
        case 1:f.unreadable_fraction_lane=true;break;
        case 2:f.wrong_world=true;break;
        case 3:f.throw_query=true;break;
        case 4:f.throw_pop=true;break;
        case 5:f.throw_free=true;break;
        case 6:f.changed_context=true;break;
        case 7:f.changed_owner=true;break;
        case 8:f.bad_body=true;break;
        case 9:f.unknown=true;break;
        case 10:f.no_context=true;break;
        case 11:f.time=1151;break;
        case 12:f.delay=60;break;
        }
        check(!f.query_anchor().valid,"missing/invalid/expired query or owner evidence never becomes clear");
    }
    { Fixture f;f.anchor_block_at=1;f.bad_fraction=true;
      check(!f.query_anchor().valid,"invalid obstacle fraction never becomes clear"); }
    { Fixture f;f.self=true;
      check(!f.query_anchor().valid&&f.calls==1,"entity identity without a validated physics owner cannot exclude an anchor obstacle"); }
    { Fixture f;f.self=true;f.native_self=true;
      check(f.query_anchor().valid&&f.calls==5&&f.component_calls>2,
            "non-ECS local component is excluded and revalidated across all clearance rays"); }
    { Fixture f;f.self=true;f.native_self=true;f.world_owner.index=138;
      f.world_owner.body={7,166,50331648};
      check(f.query_anchor().valid&&f.calls==5,
            "native shape203 excludes owner138 rather than shape203 or rigid body166"); }
    { Fixture f;f.self=true;f.native_self=true;f.anchor_block_at=2;
      check(!f.query_anchor().valid&&f.calls==2,
            "foreign obstacle behind an excluded local component still blocks the anchor"); }
    { Fixture f;f.self=true;f.native_self=true;f.foreign_component=true;
      check(!f.query_anchor().valid&&f.calls==1,"foreign non-ECS component remains an obstacle"); }
    { Fixture f;f.self=true;f.native_self=true;f.changing_component=true;
      check(!f.query_anchor().valid&&f.calls==1,"recycled native component stamp rejects before exclusion"); }
    for(unsigned failure=2;failure<=6;++failure) {
        Fixture f;f.self=true;f.native_self=true;f.reject_component_at=failure;
        check(!f.query_anchor().valid,"local component must remain authenticated after exclusion");
    }
    { Fixture f;f.many_self=true;f.native_self=true;
      check(!f.query_anchor().valid&&f.calls==9,"native component exclusions retain the eight-shape limit"); }
    for(bool wall:{false,true}) {
        Fixture f;f.self=true;f.native_self=true;
        check(!(wall?f.query_wall():f.query()).valid&&f.component_calls==0,
              "ordinary camera callers cannot acquire the all-category local component exclusion");
    }
    { Fixture f;f.many_self=true;
      check(!f.query_anchor().valid&&f.calls==1,"unresolved physics owners fail before sending shape IDs as exclusions"); }
    { Fixture f;f.unknown=true;f.allow_world_owner=true;
      check(f.query_anchor().valid,"non-ECS wall retains verified full static-world stamp"); }
    { Fixture f;f.unknown=true;f.allow_world_owner=true;f.changing_world_owner=true;
      check(!f.query_anchor().valid,"static-world incarnation change invalidates clearance"); }
    { Fixture f;f.generation=0;
      check(f.query_anchor().valid,"allocated native generation zero remains valid"); }
    { Fixture f;f.wall_normal={-.6f,0,.8f};
      auto root=f.wall_point;for(unsigned axis=0;axis<3;++axis)root[axis]+=.2f*f.wall_normal[axis];
      const auto anchor=f.query_anchor(root);
      check(anchor.valid&&std::abs(anchor.target[0]+.420624f)<.000001f&&
            std::abs(anchor.target[2]-.560832f)<.000001f,"angled wall uses original normalized direction"); }
    for(auto root:{SurfaceGeometryVector{0,1.5f,-.01f},SurfaceGeometryVector{2,1.5f,.2f},
                   SurfaceGeometryVector{0,1.5f,std::numeric_limits<float>::quiet_NaN()}}) {
        Fixture f;check(!f.query_anchor(root).valid&&f.calls==0,"unbounded or invalid root adjustments reject before ray calls");
    }
    { Fixture f;const auto anchor=f.query_anchor({0,1.5f,27.6f*.0254f});
      check(anchor.valid&&anchor.displacement==0&&anchor.checked_rays==1&&f.calls==1,
            "stationary anchor still requires nonzero outward clearance and owner revalidation");
      check(f.anchor_segments[0].start!=f.anchor_segments[0].end,"stationary proof never casts a zero-length ray"); }
    { Fixture f;f.anchor_block_at=1;
      check(!f.query_anchor({0,1.5f,27.6f*.0254f}).valid,"stationary root cannot bypass blocked outward evidence"); }
    { Fixture f;f.unreadable_fraction_lane=true;
      check(!f.query_anchor({0,1.5f,27.6f*.0254f}).valid,"stationary root cannot infer clearance from unavailable query"); }
    { Fixture f;std::array<SurfaceGeometryVector,33> offsets{};
      check(!f.query_anchor({0,1.5f,.2f},offsets).valid&&f.calls==0,"native support count is bounded"); }
    { Fixture f;std::array<SurfaceGeometryVector,1> offsets{};
      const auto empty=std::span<const SurfaceGeometryVector>(offsets.data(),0);
      check(!f.query_anchor({0,1.5f,.2f},empty).valid&&f.calls==0,"missing native support proof rejects"); }
    { Fixture f;std::array<SurfaceGeometryVector,1> offsets{{{0,std::numeric_limits<float>::infinity(),0}}};
      check(!f.query_anchor({0,1.5f,.2f},offsets).valid&&f.calls==0,"invalid native support point rejects"); }
    { Fixture f;std::array<SurfaceGeometryVector,32> offsets{};
      check(f.query_anchor({0,1.5f,.2f},offsets).valid&&f.calls==34,"every supplied native body support is checked"); }
    std::cout<<checks<<" surface geometry/native-query contract checks passed\n";
}
