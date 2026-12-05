#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace dingosdk::game::orientation_target {
// Bounded normal alignment of a supplied physical target. Translation and the
// fourth lanes remain native; the caller still enforces the measured rig limit.
inline bool align_normal(std::array<float,16>& target,std::array<float,3> normal,
                         float seconds,float rate) noexcept {
    using Vec=std::array<float,3>;
    const auto dot=[](Vec a,Vec b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    const auto cross=[](Vec a,Vec b)->Vec{return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
    const auto unit=[&](Vec& v) {
        const float length=std::sqrt(dot(v,v));
        if(!std::isfinite(length) || length<.00001f)return false;
        for(float& x:v)x/=length;
        return true;
    };
    if(!std::isfinite(seconds) || seconds<=0 || seconds>.1f || !std::isfinite(rate) || rate<=0 || rate>8 || !unit(normal))return false;
    Vec up{target[4],target[5],target[6]};if(!unit(up))return false;
    auto axis=cross(up,normal);const float cosine=std::clamp(dot(up,normal),-1.f,1.f);
    if(cosine>.99999f || !unit(axis))return false;
    const float angle=std::min(std::acos(cosine),rate*seconds),c=std::cos(angle),s=std::sin(angle);
    for(unsigned row:{0u,4u,8u}) {
        const Vec v{target[row],target[row+1],target[row+2]};const auto perpendicular=cross(axis,v);
        const float parallel=dot(axis,v)*(1-c);
        for(unsigned i=0;i<3;++i)target[row+i]=(v[i]*c+perpendicular[i]*s)+axis[i]*parallel;
    }
    return true;
}
using Matrix = std::array<float,16>;
using Quaternion = std::array<double,4>;

// A target checked now is consumed after physics advances. Reserve the angular
// travel of both observed bodies for that step instead of placing the target
// on the rejection boundary. This extrapolates measured rates; it does not
// bound a new collision impulse or replace native collision/pose checks.
inline bool motion_budget(float limit, float seconds,
        const std::array<float,3>& root_spin, const std::array<float,3>& reference_spin,
        float& available, float& travel) noexcept {
    if(!std::isfinite(limit) || limit<=0 || limit>3.14159265358979323846f ||
       !std::isfinite(seconds) || seconds<=0)return false;
    for(const auto& spin:{root_spin,reference_spin})for(float v:spin)
        if(!std::isfinite(v))return false;
    const double swept=double(seconds)*(std::hypot(double(root_spin[0]),double(root_spin[1]),double(root_spin[2]))+
        std::hypot(double(reference_spin[0]),double(reference_spin[1]),double(reference_spin[2])));
    if(!std::isfinite(swept) || swept>=limit)return false;
    const auto remaining=static_cast<float>(double(limit)-swept);
    if(!(remaining>0))return false;
    available=std::nextafter(remaining,0.f);travel=static_cast<float>(swept);
    return available>0;
}

// Rotation rows use the same convention as LinearTransform. Translation and
// SIMD fourth lanes are not part of the angular constraint.
inline bool basis_valid(const Matrix& m) noexcept {
    for(unsigned a=0;a<3;++a)for(unsigned b=0;b<=a;++b) {
        double dot{};
        for(unsigned k=0;k<3;++k)dot+=double(m[4*a+k])*m[4*b+k];
        if(!std::isfinite(dot) || std::abs(dot-(a==b?1.:0.))>.001)return false;
    }
    const double determinant=double(m[0])*(double(m[5])*m[10]-double(m[6])*m[9])-
        double(m[1])*(double(m[4])*m[10]-double(m[6])*m[8])+
        double(m[2])*(double(m[4])*m[9]-double(m[5])*m[8]);
    return std::isfinite(determinant) && determinant>0;
}
inline Matrix compose_basis(const Matrix& inner,const Matrix& outer) noexcept {
    Matrix result=inner;
    for(unsigned row=0;row<3;++row)for(unsigned axis=0;axis<3;++axis) {
        result[4*row+axis]=0;
        for(unsigned k=0;k<3;++k)result[4*row+axis]+=inner[4*row+k]*outer[4*k+axis];
    }
    return result;
}
// Carry a measured child-origin offset into a replacement parent frame.
// Only translation changes: the caller chooses the target orientation and
// independently authenticates transforms, body ownership and native limits.
// Passing an already composed child target here would apply the offset twice.
inline Matrix offset_origin(const Matrix& parent,const Matrix& child,
        const Matrix& reference) noexcept {
    std::array<float,3> local{};
    for(unsigned row=0;row<3;++row)for(unsigned axis=0;axis<3;++axis)
        local[row]+=(child[12+axis]-parent[12+axis])*parent[row*4+axis];
    auto out=reference;
    for(unsigned axis=0;axis<3;++axis)for(unsigned row=0;row<3;++row)
        out[12+axis]+=local[row]*reference[row*4+axis];
    return out;
}
inline Matrix inverse_basis(Matrix m) noexcept {
    for(unsigned row=0;row<3;++row)for(unsigned axis=0;axis<row;++axis)
        std::swap(m[4*row+axis],m[4*axis+row]);
    return m;
}
// A published reference is recomposed by native float matrix operations.
// Permit only rounding, not a different animation/contact orientation.
inline bool same_basis(const Matrix& a,const Matrix& b) noexcept {
    if(!basis_valid(a) || !basis_valid(b))return false;
    for(unsigned row=0;row<3;++row)for(unsigned axis=0;axis<3;++axis)
        if(std::abs(a[row*4+axis]-b[row*4+axis])>32*std::numeric_limits<float>::epsilon())return false;
    return true;
}
// Matches the native predicate: the largest angle between corresponding axes.
inline float error(const Matrix& actual,const Matrix& target) noexcept {
    float minimum=1;
    for(unsigned row=0;row<3;++row) {
        float dot{};
        for(unsigned axis=0;axis<3;++axis)dot+=actual[4*row+axis]*target[4*row+axis];
        minimum=std::min(minimum,dot);
    }
    return std::acos(std::clamp(minimum,-1.f,1.f));
}
inline Quaternion quaternion(const Matrix& m) noexcept {
    // Transpose the rotation rows to the conventional column matrix formula.
    const auto at=[&](unsigned r,unsigned c){return double(m[4*c+r]);};
    Quaternion q{};
    const double trace=at(0,0)+at(1,1)+at(2,2);
    if(trace>0) {
        const double s=2*std::sqrt(trace+1);
        q={(at(2,1)-at(1,2))/s,(at(0,2)-at(2,0))/s,(at(1,0)-at(0,1))/s,s/4};
    } else {
        unsigned i=0;
        if(at(1,1)>at(i,i))i=1;
        if(at(2,2)>at(i,i))i=2;
        const unsigned j=(i+1)%3,k=(i+2)%3;
        const double s=2*std::sqrt(1+at(i,i)-at(j,j)-at(k,k));
        q[i]=s/4;q[j]=(at(j,i)+at(i,j))/s;q[k]=(at(k,i)+at(i,k))/s;
        q[3]=(at(k,j)-at(j,k))/s;
    }
    double length{};for(double x:q)length+=x*x;
    length=std::sqrt(length)*(q[3]<0?-1:1);
    for(double& x:q)x/=length;
    return q;
}
inline Matrix rotation(Quaternion q) noexcept {
    const auto [x,y,z,w]=q;
    Matrix m{};
    m[0]=float(1-2*(y*y+z*z));m[1]=float(2*(x*y+z*w));m[2]=float(2*(x*z-y*w));
    m[4]=float(2*(x*y-z*w));m[5]=float(1-2*(x*x+z*z));m[6]=float(2*(y*z+x*w));
    m[8]=float(2*(x*z+y*w));m[9]=float(2*(y*z-x*w));m[10]=float(1-2*(x*x+y*y));
    return m;
}
// Sample a fixed shortest rotation arc. The caller supplies its existing phase
// duration; sampling never accumulates another turn from an earlier target.
inline bool interpolate(const Matrix& from,const Matrix& to,double fraction,Matrix& out) noexcept {
    if(!basis_valid(from) || !basis_valid(to) || !std::isfinite(fraction) || fraction<0 || fraction>1)return false;
    if(fraction==1) {out=to;return true;}
    const auto q=quaternion(compose_basis(inverse_basis(from),to));
    const double half=std::acos(std::clamp(q[3],0.,1.));
    const double sine=std::sin(half);
    Matrix result=to;
    auto basis=from;
    if(sine>0) {
        const double scale=std::sin(half*fraction)/sine;
        basis=compose_basis(from,rotation({q[0]*scale,q[1]*scale,q[2]*scale,std::cos(half*fraction)}));
    }
    for(unsigned row=0;row<3;++row)for(unsigned axis=0;axis<3;++axis)
        result[4*row+axis]=basis[4*row+axis];
    if(!basis_valid(result))return false;
    out=result;return true;
}
struct Result {float requested_error{},applied_error{},fraction{};};
// Closest point on the shortest rotation arc satisfying the supplied native
// per-axis constraint. This neither moves a body nor changes the constraint.
inline bool bound(const Matrix& actual,const Matrix& requested,float limit,
        Matrix& out,Result& report) noexcept {
    if(!basis_valid(actual) || !basis_valid(requested) || !std::isfinite(limit) ||
       !(limit>0) || limit>3.14159265358979323846f)return false;
    Result result;result.requested_error=error(actual,requested);
    if(result.requested_error<limit) {
        result.applied_error=result.requested_error;result.fraction=1;
        out=requested;report=result;return true;
    }
    const auto q=quaternion(compose_basis(inverse_basis(actual),requested));
    const double half=std::acos(std::clamp(q[3],0.,1.));
    const double sine=std::sin(half);
    if(!(sine>0) || !std::isfinite(sine))return false;
    const auto sample=[&](double fraction) {
        const double scale=std::sin(half*fraction)/sine;
        const auto turned=compose_basis(actual,rotation({q[0]*scale,q[1]*scale,q[2]*scale,std::cos(half*fraction)}));
        Matrix candidate=requested;
        for(unsigned row=0;row<3;++row)for(unsigned axis=0;axis<3;++axis)
            candidate[4*row+axis]=turned[4*row+axis];
        return candidate;
    };
    double low=0,high=1;
    Matrix candidate=sample(0);
    if(!(error(actual,candidate)<limit))return false;
    // Float output precision, not a gameplay rate or duration.
    for(unsigned bit=0;bit<24;++bit) {
        const double middle=(low+high)/2;
        const auto trial=sample(middle);
        if(error(actual,trial)<limit){low=middle;candidate=trial;}else high=middle;
    }
    if(!basis_valid(candidate))return false;
    result.applied_error=error(actual,candidate);result.fraction=float(low);
    out=candidate;report=result;return true;
}
// Shared native articulated-target composition. The caller retains ownership
// and supplies its existing complete-transform validator; these functions do
// not change collision checks, motion limits or body/trajectory authority.
// Outputs are committed only after the complete target transaction validates.
template<class Validate> inline bool rebase_articulated_targets(const std::array<float,48>& supplied,
        const std::array<float,3>& origin,const std::array<float,16>& target,
        std::array<float,48>& result,Validate valid) noexcept {
    std::array<float,16> local{},world{},inverse{};
    std::copy_n(supplied.begin(),16,local.begin());
    std::copy_n(supplied.begin()+16,16,world.begin());
    std::copy_n(supplied.begin()+32,16,inverse.begin());
    if(!valid(local) || !valid(world) ||
       !valid(inverse) || !valid(target))return false;
    for(float v:origin)if(!std::isfinite(v) || std::abs(v)>1000000)return false;
    // Refuse a target set whose inverse belongs to a different preparation.
    for(unsigned column=0;column<3;++column)for(unsigned axis=0;axis<3;++axis)
        if(std::abs(inverse[column*4+axis]-world[axis*4+column])>.05f)return false;
    for(unsigned axis=0;axis<3;++axis) {
        float v=inverse[12+axis];
        for(unsigned j=0;j<3;++j)v+=world[axis*4+j]*world[12+j];
        if(!std::isfinite(v) || std::abs(v)>.05f)return false;
    }
    std::array<float,16> moved=local,new_inverse=inverse;
    const auto rotate=[&](const std::array<float,3>& vector) {
        std::array<float,3> out{};
        for(unsigned column=0;column<3;++column) {
            float coefficient{};
            for(unsigned axis=0;axis<3;++axis)coefficient+=world[column*4+axis]*vector[axis];
            for(unsigned axis=0;axis<3;++axis)out[axis]+=target[column*4+axis]*coefficient;
        }
        return out;
    };
    for(unsigned column=0;column<3;++column) {
        const auto basis=rotate({local[column*4],local[column*4+1],local[column*4+2]});
        for(unsigned axis=0;axis<3;++axis)moved[column*4+axis]=basis[axis];
    }
    const auto displacement=rotate({local[12]+origin[0]-world[12],
        local[13]+origin[1]-world[13],local[14]+origin[2]-world[14]});
    for(unsigned axis=0;axis<3;++axis) {
        moved[12+axis]=target[12+axis]+displacement[axis]-origin[axis];
        new_inverse[12+axis]=0;
        for(unsigned j=0;j<3;++j) {
            new_inverse[axis*4+j]=target[j*4+axis];
            new_inverse[12+axis]-=target[axis*4+j]*target[12+j];
        }
    }
    if(!valid(moved) || !valid(new_inverse))return false;
    result=supplied;
    std::copy(moved.begin(),moved.end(),result.begin());
    std::copy(target.begin(),target.end(),result.begin()+16);
    std::copy(new_inverse.begin(),new_inverse.end(),result.begin()+32);
    return true;
}

template<class Validate> inline bool bound_articulated_reference(const std::array<float,48>& supplied,
        const std::array<float,3>& origin,const std::array<float,16>& local_root,
        const std::array<float,16>& actual,float limit,std::array<float,16>& target,
        Result& report,float target_limit,
        const std::array<float,16>* owned_reference,Validate valid) noexcept {
    namespace orientation=dingosdk::game::orientation_target;
    std::array<float,16> local{},world{};
    std::copy_n(supplied.begin(),16,local.begin());
    std::copy_n(supplied.begin()+16,16,world.begin());
    if(!orientation::basis_valid(local_root) || !orientation::basis_valid(local) ||
       !orientation::basis_valid(actual) || !std::isfinite(limit) || !(limit>0) ||
       limit>3.14159265358979323846f)return false;
    const auto original_reference=orientation::compose_basis(local_root,local);
    // An already invalid native pose remains a genuine cancellation. During
    // a continuing owned target the caller proves the preceding reference is ours: native
    // ground preparation can otherwise restore its preceding contact basis.
    const auto& preceding=owned_reference?*owned_reference:original_reference;
    if(!orientation::basis_valid(preceding) || orientation::error(actual,preceding)>limit)return false;
    if(target_limit==0)target_limit=limit;
    if(!std::isfinite(target_limit) || target_limit<=0 || target_limit>limit)return false;
    if(!valid(target))return false;
    const auto reference=target;
    // Converting back through the native float matrices can round the result
    // past the boundary. Tighten only by that measured numerical overshoot;
    // this is not another gameplay angle or turn-rate setting.
    float numerical_limit=target_limit;
    for(unsigned attempt=0;attempt<24;++attempt) {
        std::array<float,16> bounded{};
        orientation::Result result;
        if(!orientation::bound(actual,reference,numerical_limit,bounded,result))return false;
        const auto correction=orientation::compose_basis(orientation::inverse_basis(original_reference),bounded);
        auto candidate=orientation::compose_basis(world,correction);
        for(unsigned axis=0;axis<3;++axis)candidate[12+axis]=target[12+axis];
        std::array<float,48> requested{};
        if(!rebase_articulated_targets(supplied,origin,candidate,requested,valid))return false;
        std::copy_n(requested.begin(),16,local.begin());
        result.applied_error=orientation::error(actual,orientation::compose_basis(local_root,local));
        if(result.applied_error<=target_limit) {target=candidate;report=result;return true;}
        numerical_limit=std::nextafter(numerical_limit-(result.applied_error-target_limit),0.f);
    }
    return false;
}

template<class Validate> inline bool prepared_articulated_drive(const std::array<float,16>& local_root,
        const std::array<float,16>& local_target,const std::array<float,3>& origin,
        const std::array<float,16>& actual,const std::array<float,16>& prepared_board,
        const std::array<float,16>& reference,const std::array<float,16>& supplied,
        float limit,std::array<float,16>& result,Validate valid) noexcept {
    for(const auto& matrix:{local_root,local_target,actual,prepared_board,reference,supplied})
        if(!valid(matrix))return false;
    for(float value:origin)if(!std::isfinite(value) || std::abs(value)>1000000)return false;
    if(!std::isfinite(limit) || limit<=0 || limit>3.14159265358979323846f ||
       error(actual,reference)>limit)return false;
    auto expected=compose_basis(local_root,local_target);
    for(unsigned axis=0;axis<3;++axis) {
        expected[12+axis]=local_target[12+axis]+origin[axis];
        for(unsigned row=0;row<3;++row)
            expected[12+axis]+=local_root[12+row]*local_target[row*4+axis];
    }
    auto candidate=supplied;
    for(unsigned row=0;row<4;++row)for(unsigned axis=0;axis<3;++axis) {
        const auto lane=row*4+axis;
        // Float matrix publication tolerance, not a movement allowance.
        if(std::abs(reference[lane]-expected[lane])>.001f ||
           supplied[lane]!=prepared_board[lane])return false;
        candidate[lane]=reference[lane];
    }
    result=candidate;
    return true;
}

}
