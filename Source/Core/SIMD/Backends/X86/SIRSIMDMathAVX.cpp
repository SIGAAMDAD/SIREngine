// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#include <Core/SIMD/Backends/Scalar/SIRSIMDMathScalarOps.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDNumericScalar.h>
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#include <immintrin.h>
#if defined(__GNUC__) || defined(__clang__)
#define SIR_MATH_TARGET __attribute__((target("avx")))
#else
#define SIR_MATH_TARGET
#endif
SIR_MATH_TARGET static void sirMathAVX_add(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);const __m256 b=_mm256_loadu_ps(pB+i);_mm256_storeu_ps(out+i,_mm256_add_ps(a,b)); } if(i<n) { sirSIMDScalar_add(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_subtract(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);const __m256 b=_mm256_loadu_ps(pB+i);_mm256_storeu_ps(out+i,_mm256_sub_ps(a,b)); } if(i<n) { sirSIMDScalar_subtract(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_multiply(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);const __m256 b=_mm256_loadu_ps(pB+i);_mm256_storeu_ps(out+i,_mm256_mul_ps(a,b)); } if(i<n) { sirSIMDScalar_multiply(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_divide(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);const __m256 b=_mm256_loadu_ps(pB+i);_mm256_storeu_ps(out+i,_mm256_div_ps(a,b)); } if(i<n) { sirSIMDScalar_divide(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_sqrt(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_sqrt_ps(a)); } if(i<n) { sirSIMDScalar_sqrt(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_reciprocal(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_div_ps(_mm256_set1_ps(1.0f),a)); } if(i<n) { sirSIMDScalar_reciprocal(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_inverseSqrt(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_div_ps(_mm256_set1_ps(1.0f),_mm256_sqrt_ps(a))); } if(i<n) { sirSIMDScalar_inverseSqrt(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_lerp(float* out,const float* pA,const float* pB,const float* pC,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);const __m256 b=_mm256_loadu_ps(pB+i);const __m256 c=_mm256_loadu_ps(pC+i);_mm256_storeu_ps(out+i,_mm256_add_ps(a,_mm256_mul_ps(_mm256_sub_ps(b,a),c))); } if(i<n) { sirSIMDScalar_lerp(out+i,pA+i,pB+i,pC+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_abs(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_andnot_ps(_mm256_set1_ps(-0.0f),a)); } if(i<n) { sirSIMDScalar_abs(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_negate(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_xor_ps(_mm256_set1_ps(-0.0f),a)); } if(i<n) { sirSIMDScalar_negate(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_floor(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_round_ps(a,_MM_FROUND_TO_NEG_INF|_MM_FROUND_NO_EXC)); } if(i<n) { sirSIMDScalar_floor(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_ceil(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_round_ps(a,_MM_FROUND_TO_POS_INF|_MM_FROUND_NO_EXC)); } if(i<n) { sirSIMDScalar_ceil(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_trunc(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 a=_mm256_loadu_ps(pA+i);_mm256_storeu_ps(out+i,_mm256_round_ps(a,_MM_FROUND_TO_ZERO|_MM_FROUND_NO_EXC)); } if(i<n) { sirSIMDScalar_trunc(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathAVX_dot3(float* o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { _mm256_storeu_ps(o+i,_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(_mm256_loadu_ps(a.pX+i),_mm256_loadu_ps(b.pX+i)),_mm256_mul_ps(_mm256_loadu_ps(a.pY+i),_mm256_loadu_ps(b.pY+i))),_mm256_mul_ps(_mm256_loadu_ps(a.pZ+i),_mm256_loadu_ps(b.pZ+i)))); } if(i<n) { sirSIMDDot3Scalar(o+i,{a.pX+i,a.pY+i,a.pZ+i},{b.pX+i,b.pY+i,b.pZ+i},n-i); } }
SIR_MATH_TARGET static void sirMathAVX_cross3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 ax=_mm256_loadu_ps(a.pX+i),ay=_mm256_loadu_ps(a.pY+i),az=_mm256_loadu_ps(a.pZ+i),bx=_mm256_loadu_ps(b.pX+i),by=_mm256_loadu_ps(b.pY+i),bz=_mm256_loadu_ps(b.pZ+i);_mm256_storeu_ps(o.pX+i,_mm256_sub_ps(_mm256_mul_ps(ay,bz),_mm256_mul_ps(az,by)));_mm256_storeu_ps(o.pY+i,_mm256_sub_ps(_mm256_mul_ps(az,bx),_mm256_mul_ps(ax,bz)));_mm256_storeu_ps(o.pZ+i,_mm256_sub_ps(_mm256_mul_ps(ax,by),_mm256_mul_ps(ay,bx))); } if(i<n) { sirSIMDCross3Scalar({o.pX+i,o.pY+i,o.pZ+i},{a.pX+i,a.pY+i,a.pZ+i},{b.pX+i,b.pY+i,b.pZ+i},n-i); } }
SIR_MATH_TARGET static void sirMathAVX_transform3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const float m[3][4],uint32_t n) noexcept { uint32_t i=0;for(;n-i>=8;i+=8) { const __m256 x=_mm256_loadu_ps(a.pX+i),y=_mm256_loadu_ps(a.pY+i),z=_mm256_loadu_ps(a.pZ+i);float* dest[3]={o.pX,o.pY,o.pZ};for(uint32_t j=0;j<3;++j) { _mm256_storeu_ps(dest[j]+i,_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(x,_mm256_set1_ps(m[j][0])),_mm256_mul_ps(y,_mm256_set1_ps(m[j][1]))),_mm256_mul_ps(z,_mm256_set1_ps(m[j][2]))),_mm256_set1_ps(m[j][3]))); } } if(i<n) { sirSIMDTransform3Scalar({o.pX+i,o.pY+i,o.pZ+i},{a.pX+i,a.pY+i,a.pZ+i},m,n-i); } }
SIR_MATH_TARGET static SIRBVHPacketMasks sirMathAVX_frustum(const SIRSIMDBoundsPacket& b,const float p[6][4],uint32_t planeMask,uint32_t valid,uint32_t n) noexcept
{
 SIRBVHPacketMasks result{valid,valid};
 for(uint32_t offset=0;offset<n;offset+=8) {
  float data[6][8]{};const float* src[6]={b.pCenterX,b.pCenterY,b.pCenterZ,b.pExtentX,b.pExtentY,b.pExtentZ};
  const uint32_t count=(n-offset<8)?n-offset:8;
  for(uint32_t j=0;j<6;++j) { for(uint32_t k=0;k<count;++k) { data[j][k]=src[j][offset+k]; } }
  const __m256 cx=_mm256_loadu_ps(data[0]),cy=_mm256_loadu_ps(data[1]),cz=_mm256_loadu_ps(data[2]),ex=_mm256_loadu_ps(data[3]),ey=_mm256_loadu_ps(data[4]),ez=_mm256_loadu_ps(data[5]);
  for(uint32_t j=0;j<6;++j) {
   if(!(planeMask&(1u<<j))) { continue; }
   const __m256 nx=_mm256_set1_ps(p[j][0]),ny=_mm256_set1_ps(p[j][1]),nz=_mm256_set1_ps(p[j][2]);
   const __m256 x=_mm256_mul_ps(nx,cx),y=_mm256_mul_ps(ny,cy),z=_mm256_mul_ps(nz,cz);
   const __m256 s=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(x,y),z),_mm256_set1_ps(p[j][3]));
   const __m256 r=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.0f),nx),ex),_mm256_mul_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.0f),ny),ey)),_mm256_mul_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.0f),nz),ez));
   const __m256 mag=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(_mm256_andnot_ps(_mm256_set1_ps(-0.0f),x),_mm256_andnot_ps(_mm256_set1_ps(-0.0f),y)),_mm256_andnot_ps(_mm256_set1_ps(-0.0f),z)),_mm256_set1_ps(std::fabs(p[j][3]))),r);
   float distances[8],radii[8],magnitudes[8];_mm256_storeu_ps(distances,s);_mm256_storeu_ps(radii,r);_mm256_storeu_ps(magnitudes,mag);
   for(uint32_t k=0;k<count;++k) { const uint32_t bit=1u<<(offset+k);if(!(result.nCandidates&bit)) { continue; }const float d=distances[k],radius=radii[k],m=magnitudes[k];const float margin=m*2e-6f+1e-35f;
    if(std::isfinite(m)&&std::isfinite(d)&&std::isfinite(radius)) { if(d+radius<-margin) { result.nCandidates&=~bit;result.nFullyInside&=~bit;continue; }if(d-radius>=margin) { continue; } }
    const SIRBVHPacketMasks exact=sirSIMDFrustumScalar(b,p,1u<<j,bit,n);if(!(exact.nCandidates&bit)) { result.nCandidates&=~bit; }if(!(exact.nFullyInside&bit)) { result.nFullyInside&=~bit; }
   }
  }
 }return result;
}
// Packet computations use binary64 to match the scalar conservative slab tests.
SIR_MATH_TARGET static uint32_t sirMathAVX_aabb(const SIRSIMDBoundsPacket& b,const SIRSIMDBoxQuery& q,uint32_t valid,uint32_t n) noexcept
{
 uint32_t mask=valid;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};
 for(uint32_t offset=0;offset<n;offset+=4) { const uint32_t count=n-offset<4?n-offset:4;
  for(uint32_t axis=0;axis<3;++axis) { double centers[4]{},extents[4]{},lo[4],hi[4];for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const __m256d cv=_mm256_loadu_pd(centers),ev=_mm256_loadu_pd(extents);_mm256_storeu_pd(lo,_mm256_sub_pd(cv,ev));_mm256_storeu_pd(hi,_mm256_add_pd(cv,ev));
   for(uint32_t j=0;j<count;++j) { if(hi[j]<q.szMin[axis]||lo[j]>q.szMax[axis]) { mask&=~(1u<<(offset+j)); } }
  }
 }return mask;
}
SIR_MATH_TARGET static uint32_t sirMathAVX_sphere(const SIRSIMDBoundsPacket& b,const SIRSIMDSphereQuery& q,uint32_t valid,uint32_t n) noexcept
{
 uint32_t mask=valid;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};const double radius2=double(q.fRadius)*q.fRadius;
 for(uint32_t offset=0;offset<n;offset+=4) { const uint32_t count=n-offset<4?n-offset:4;__m256d d2=_mm256_set1_pd(0.0);
  for(uint32_t axis=0;axis<3;++axis) { double centers[4]{},extents[4]{};for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const __m256d cv=_mm256_loadu_pd(centers),ev=_mm256_loadu_pd(extents),qv=_mm256_set1_pd(q.szCenter[axis]);const __m256d delta=_mm256_max_pd(_mm256_sub_pd(qv,cv),_mm256_sub_pd(cv,qv));const __m256d distance=_mm256_max_pd(_mm256_sub_pd(delta,ev),_mm256_set1_pd(0.0));d2=_mm256_add_pd(d2,_mm256_mul_pd(distance,distance));
  }double dist[4];_mm256_storeu_pd(dist,d2);for(uint32_t j=0;j<count;++j) { if(dist[j]>radius2) { mask&=~(1u<<(offset+j)); } }
 }return mask;
}
SIR_MATH_TARGET static SIRBVHRayPacketResult sirMathAVX_ray(const SIRSIMDBoundsPacket& b,const SIRSIMDRayQuery& q,uint32_t valid,uint32_t n) noexcept
{
 SIRBVHRayPacketResult result{valid,{}};const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};for(uint32_t i=0;i<8;++i) { result.szEntry[i]=std::numeric_limits<float>::infinity(); }
 for(uint32_t offset=0;offset<n;offset+=4) { const uint32_t count=n-offset<4?n-offset:4;__m256d lo=_mm256_set1_pd(q.fMin),hi=_mm256_set1_pd(q.fMax);
  for(uint32_t axis=0;axis<3;++axis) { double centers[4]{},extents[4]{};for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const __m256d cv=_mm256_loadu_pd(centers),ev=_mm256_loadu_pd(extents);const __m256d low=_mm256_sub_pd(cv,ev),high=_mm256_add_pd(cv,ev);const __m256d origin=_mm256_set1_pd(q.szOrigin[axis]);
   if(q.szDirection[axis]==0) { double l[4],h[4];_mm256_storeu_pd(l,low);_mm256_storeu_pd(h,high);for(uint32_t j=0;j<count;++j) { if(q.szOrigin[axis]<l[j]||q.szOrigin[axis]>h[j]) { result.nCandidates&=~(1u<<(offset+j)); } }continue; }
   const __m256d direction=_mm256_set1_pd(q.szDirection[axis]);const __m256d a=_mm256_div_pd(_mm256_sub_pd(low,origin),direction),z=_mm256_div_pd(_mm256_sub_pd(high,origin),direction);lo=_mm256_max_pd(lo,_mm256_min_pd(a,z));hi=_mm256_min_pd(hi,_mm256_max_pd(a,z));
  }double entries[4],exits[4];_mm256_storeu_pd(entries,lo);_mm256_storeu_pd(exits,hi);for(uint32_t j=0;j<count;++j) { const uint32_t bit=1u<<(offset+j);if(entries[j]>exits[j]) { result.nCandidates&=~bit; }if(result.nCandidates&bit) { result.szEntry[offset+j]=float(entries[j]); } }
 }return result;
}
SIR_MATH_TARGET static void sirMathAVX_normalize3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=8;i+=8) {
  const __m256 x=_mm256_loadu_ps(a.pX+i),y=_mm256_loadu_ps(a.pY+i),z=_mm256_loadu_ps(a.pZ+i);
  const __m256 squared=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(x,x),_mm256_mul_ps(y,y)),_mm256_mul_ps(z,z));
  float lengths[8],ox[8],oy[8],oz[8];
  _mm256_storeu_ps(lengths,squared);const __m256 length=_mm256_sqrt_ps(squared);
  _mm256_storeu_ps(ox,_mm256_div_ps(x,length));_mm256_storeu_ps(oy,_mm256_div_ps(y,length));_mm256_storeu_ps(oz,_mm256_div_ps(z,length));
  for(uint32_t j=0;j<8;++j) {
   if(!std::isnormal(lengths[j])) { sirSIMDNormalize3Lane(o,a,i+j);continue; }
   o.pX[i+j]=ox[j];o.pY[i+j]=oy[j];o.pZ[i+j]=oz[j];
  }
 }
 for(;i<nCount;++i) { sirSIMDNormalize3Lane(o,a,i); }
}
SIR_MATH_TARGET static void sirMathAVX_dot4(float* o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=8;i+=8) {
  __m256 result=_mm256_mul_ps(_mm256_loadu_ps(a.szComponents[0]+i),_mm256_loadu_ps(b.szComponents[0]+i));
  for(uint32_t k=1;k<4;++k) { result=_mm256_add_ps(result,_mm256_mul_ps(_mm256_loadu_ps(a.szComponents[k]+i),_mm256_loadu_ps(b.szComponents[k]+i))); }
  _mm256_storeu_ps(o+i,result);
 }
 for(;i<nCount;++i) { sirSIMDDot4Lane(o,a,b,i); }
}
SIR_MATH_TARGET static void sirMathAVX_quaternionMultiply(const SIRSIMDVec4Stream& o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=8;i+=8) {
  const __m256 ax=_mm256_loadu_ps(a.szComponents[0]+i),ay=_mm256_loadu_ps(a.szComponents[1]+i),az=_mm256_loadu_ps(a.szComponents[2]+i),aw=_mm256_loadu_ps(a.szComponents[3]+i);
  const __m256 bx=_mm256_loadu_ps(b.szComponents[0]+i),by=_mm256_loadu_ps(b.szComponents[1]+i),bz=_mm256_loadu_ps(b.szComponents[2]+i),bw=_mm256_loadu_ps(b.szComponents[3]+i);
  _mm256_storeu_ps(o.szComponents[0]+i,_mm256_sub_ps(_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(aw,bx),_mm256_mul_ps(ax,bw)),_mm256_mul_ps(ay,bz)),_mm256_mul_ps(az,by)));
  _mm256_storeu_ps(o.szComponents[1]+i,_mm256_add_ps(_mm256_add_ps(_mm256_sub_ps(_mm256_mul_ps(aw,by),_mm256_mul_ps(ax,bz)),_mm256_mul_ps(ay,bw)),_mm256_mul_ps(az,bx)));
  _mm256_storeu_ps(o.szComponents[2]+i,_mm256_add_ps(_mm256_sub_ps(_mm256_add_ps(_mm256_mul_ps(aw,bz),_mm256_mul_ps(ax,by)),_mm256_mul_ps(ay,bx)),_mm256_mul_ps(az,bw)));
  _mm256_storeu_ps(o.szComponents[3]+i,_mm256_sub_ps(_mm256_sub_ps(_mm256_sub_ps(_mm256_mul_ps(aw,bw),_mm256_mul_ps(ax,bx)),_mm256_mul_ps(ay,by)),_mm256_mul_ps(az,bz)));
 }
 for(;i<nCount;++i) { sirSIMDQuaternionMultiplyLane(o,a,b,i); }
}
SIR_MATH_TARGET static void sirMathAVX_matrixMultiply4(const SIRSIMDMatrix4Stream& o,const SIRSIMDConstMatrix4Stream& a,const SIRSIMDConstMatrix4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=8;i+=8) {
  for(uint32_t r=0;r<4;++r) { for(uint32_t c=0;c<4;++c) {
   __m256 sum=_mm256_mul_ps(_mm256_loadu_ps(a.szElements[r*4]+i),_mm256_loadu_ps(b.szElements[c]+i));
   for(uint32_t k=1;k<4;++k) { sum=_mm256_add_ps(sum,_mm256_mul_ps(_mm256_loadu_ps(a.szElements[r*4+k]+i),_mm256_loadu_ps(b.szElements[k*4+c]+i))); }
   _mm256_storeu_ps(o.szElements[r*4+c]+i,sum);
  } }
 }
 for(;i<nCount;++i) { sirSIMDMatrixMultiply4Lane(o,a,b,i); }
}
template<SIRSIMDF64UnaryOperation Op> SIR_MATH_TARGET static void numericAVXF64UnaryOp(double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	uint32_t i=0;
	for(;nCount-i>=4;i+=4) {
		const __m256d v=_mm256_loadu_pd(pIn+i);
		__m256d result;
		if constexpr(Op==SIRSIMDF64UnaryOperation::Sqrt) { result=_mm256_sqrt_pd(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Reciprocal) { result=_mm256_div_pd(_mm256_set1_pd(1.0),v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::InverseSqrt) { result=_mm256_div_pd(_mm256_set1_pd(1.0),_mm256_sqrt_pd(v)); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Negate) { result=_mm256_xor_pd(v,_mm256_set1_pd(-0.0)); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Abs) { result=_mm256_andnot_pd(_mm256_set1_pd(-0.0),v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Floor) { result=_mm256_floor_pd(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Ceil) { result=_mm256_ceil_pd(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Trunc) { result=_mm256_round_pd(v,_MM_FROUND_TO_ZERO|_MM_FROUND_NO_EXC); }
		_mm256_storeu_pd(pOut+i,result);
	}
	if(i<nCount) { numericF64UnaryScalarOp<Op>(pOut+i,pIn+i,nCount-i); }
}
SIR_MATH_TARGET static void numericAVXF64Unary(SIRSIMDF64UnaryOperation eOp,double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	switch(eOp) {
	case SIRSIMDF64UnaryOperation::Sqrt: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Sqrt>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Reciprocal: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Reciprocal>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::InverseSqrt: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::InverseSqrt>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Negate: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Negate>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Abs: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Abs>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Floor: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Floor>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Ceil: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Ceil>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Trunc: numericAVXF64UnaryOp<SIRSIMDF64UnaryOperation::Trunc>(pOut,pIn,nCount); return;
	default: numericF64UnaryScalar(eOp,pOut,pIn,nCount); return;
	}
}
template<SIRSIMDF64BinaryOperation Op> SIR_MATH_TARGET static void numericAVXF64BinaryOp(const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	uint32_t i=0;
	const uint32_t nCount=rStream.nCount;
	for(;nCount-i>=4;i+=4) {
		const __m256d a=_mm256_loadu_pd(rStream.pLeft+i);
		const __m256d b=_mm256_loadu_pd(rStream.pRight+i);
		__m256d result;
		if constexpr(Op==SIRSIMDF64BinaryOperation::Add) { result=_mm256_add_pd(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Subtract) { result=_mm256_sub_pd(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Multiply) { result=_mm256_mul_pd(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Divide) { result=_mm256_div_pd(a,b); }
		_mm256_storeu_pd(rStream.pOutput+i,result);
	}
	if(i<nCount) { numericF64BinaryScalarOp<Op>({rStream.pOutput+i,rStream.pLeft+i,rStream.pRight+i,nCount-i}); }
}
SIR_MATH_TARGET static void numericAVXF64Binary(SIRSIMDF64BinaryOperation eOp,const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	switch(eOp) {
	case SIRSIMDF64BinaryOperation::Add: numericAVXF64BinaryOp<SIRSIMDF64BinaryOperation::Add>(rStream); return;
	case SIRSIMDF64BinaryOperation::Subtract: numericAVXF64BinaryOp<SIRSIMDF64BinaryOperation::Subtract>(rStream); return;
	case SIRSIMDF64BinaryOperation::Multiply: numericAVXF64BinaryOp<SIRSIMDF64BinaryOperation::Multiply>(rStream); return;
	case SIRSIMDF64BinaryOperation::Divide: numericAVXF64BinaryOp<SIRSIMDF64BinaryOperation::Divide>(rStream); return;
	default: numericF64BinaryScalar(eOp,rStream); return;
	}
}

static SIRSIMDNumericKernelTable getAVXNumericKernels(void) noexcept
{
	SIRSIMDNumericKernelTable table=getSSE2NumericKernels();
	table.unary64=numericAVXF64Unary;
	table.binary64=numericAVXF64Binary;
	return table;
}
const SIRSIMDMathKernelTable& sirGetAVXMathKernels(void) noexcept
{
 static const SIRSIMDMathKernelTable s_Table={SIRSIMDBackend::AVX,
  sirMathAVX_sqrt,
  sirMathAVX_reciprocal,
  sirMathAVX_inverseSqrt,
  sirMathAVX_abs,
  sirMathAVX_negate,
  sirMathAVX_floor,
  sirMathAVX_ceil,
  sirMathAVX_trunc,
  sirSIMDScalar_round,
  sirSIMDScalar_sin,
  sirSIMDScalar_cos,
  sirSIMDScalar_tan,
  sirSIMDScalar_asin,
  sirSIMDScalar_acos,
  sirSIMDScalar_atan,
  sirSIMDScalar_sinh,
  sirSIMDScalar_cosh,
  sirSIMDScalar_tanh,
  sirSIMDScalar_exp,
  sirSIMDScalar_exp2,
  sirSIMDScalar_exp10,
  sirSIMDScalar_log,
  sirSIMDScalar_log2,
  sirSIMDScalar_log10,
  sirMathAVX_add,
  sirMathAVX_subtract,
  sirMathAVX_multiply,
  sirMathAVX_divide,
  sirSIMDScalar_min,
  sirSIMDScalar_max,
  sirSIMDScalar_remainder,
  sirSIMDScalar_mod,
  sirSIMDScalar_pow,
  sirSIMDScalar_atan2,
  sirSIMDScalar_fma,
  sirMathAVX_lerp,
  sirSIMDScalar_negativeMultiplySubtract,
  sirMathAVX_dot3,
  sirMathAVX_cross3,
  sirMathAVX_transform3,
  sirMathAVX_frustum,
  sirMathAVX_aabb,
  sirMathAVX_sphere,
  sirMathAVX_ray,
  sirMathAVX_normalize3,
  sirMathAVX_dot4,
  sirMathAVX_quaternionMultiply,
  sirMathAVX_matrixMultiply4,
  quantizedOverlapSSE2,
  getAVXNumericKernels(),
 };
 return s_Table;
}
#undef SIR_MATH_TARGET
#endif
