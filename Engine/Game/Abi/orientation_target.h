#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace dingosdk::game::orientation_target {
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
}
