// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#include <Core/SIMD/Backends/Scalar/SIRSIMDMathScalarOps.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDNumericScalar.h>
#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#define SIR_MATH_TARGET
SIR_MATH_TARGET static void sirMathNEON_add(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);const float32x4_t b=vld1q_f32(pB+i);vst1q_f32(out+i,vaddq_f32(a,b)); } if(i<n) { sirSIMDScalar_add(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_subtract(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);const float32x4_t b=vld1q_f32(pB+i);vst1q_f32(out+i,vsubq_f32(a,b)); } if(i<n) { sirSIMDScalar_subtract(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_multiply(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);const float32x4_t b=vld1q_f32(pB+i);vst1q_f32(out+i,vmulq_f32(a,b)); } if(i<n) { sirSIMDScalar_multiply(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_divide(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);const float32x4_t b=vld1q_f32(pB+i);vst1q_f32(out+i,vdivq_f32(a,b)); } if(i<n) { sirSIMDScalar_divide(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_sqrt(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vsqrtq_f32(a)); } if(i<n) { sirSIMDScalar_sqrt(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_reciprocal(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vdivq_f32(vdupq_n_f32(1.0f),a)); } if(i<n) { sirSIMDScalar_reciprocal(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_inverseSqrt(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vdivq_f32(vdupq_n_f32(1.0f),vsqrtq_f32(a))); } if(i<n) { sirSIMDScalar_inverseSqrt(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_lerp(float* out,const float* pA,const float* pB,const float* pC,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);const float32x4_t b=vld1q_f32(pB+i);const float32x4_t c=vld1q_f32(pC+i);vst1q_f32(out+i,vaddq_f32(a,vmulq_f32(vsubq_f32(b,a),c))); } if(i<n) { sirSIMDScalar_lerp(out+i,pA+i,pB+i,pC+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_abs(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vabsq_f32(a)); } if(i<n) { sirSIMDScalar_abs(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_negate(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vnegq_f32(a)); } if(i<n) { sirSIMDScalar_negate(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_floor(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vrndmq_f32(a)); } if(i<n) { sirSIMDScalar_floor(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_ceil(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vrndpq_f32(a)); } if(i<n) { sirSIMDScalar_ceil(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_trunc(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t a=vld1q_f32(pA+i);vst1q_f32(out+i,vrndq_f32(a)); } if(i<n) { sirSIMDScalar_trunc(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathNEON_dot3(float* o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { vst1q_f32(o+i,vaddq_f32(vaddq_f32(vmulq_f32(vld1q_f32(a.pX+i),vld1q_f32(b.pX+i)),vmulq_f32(vld1q_f32(a.pY+i),vld1q_f32(b.pY+i))),vmulq_f32(vld1q_f32(a.pZ+i),vld1q_f32(b.pZ+i)))); } if(i<n) { sirSIMDDot3Scalar(o+i,{a.pX+i,a.pY+i,a.pZ+i},{b.pX+i,b.pY+i,b.pZ+i},n-i); } }
SIR_MATH_TARGET static void sirMathNEON_cross3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t ax=vld1q_f32(a.pX+i),ay=vld1q_f32(a.pY+i),az=vld1q_f32(a.pZ+i),bx=vld1q_f32(b.pX+i),by=vld1q_f32(b.pY+i),bz=vld1q_f32(b.pZ+i);vst1q_f32(o.pX+i,vsubq_f32(vmulq_f32(ay,bz),vmulq_f32(az,by)));vst1q_f32(o.pY+i,vsubq_f32(vmulq_f32(az,bx),vmulq_f32(ax,bz)));vst1q_f32(o.pZ+i,vsubq_f32(vmulq_f32(ax,by),vmulq_f32(ay,bx))); } if(i<n) { sirSIMDCross3Scalar({o.pX+i,o.pY+i,o.pZ+i},{a.pX+i,a.pY+i,a.pZ+i},{b.pX+i,b.pY+i,b.pZ+i},n-i); } }
SIR_MATH_TARGET static void sirMathNEON_transform3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const float m[3][4],uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const float32x4_t x=vld1q_f32(a.pX+i),y=vld1q_f32(a.pY+i),z=vld1q_f32(a.pZ+i);float* dest[3]={o.pX,o.pY,o.pZ};for(uint32_t j=0;j<3;++j) { vst1q_f32(dest[j]+i,vaddq_f32(vaddq_f32(vaddq_f32(vmulq_f32(x,vdupq_n_f32(m[j][0])),vmulq_f32(y,vdupq_n_f32(m[j][1]))),vmulq_f32(z,vdupq_n_f32(m[j][2]))),vdupq_n_f32(m[j][3]))); } } if(i<n) { sirSIMDTransform3Scalar({o.pX+i,o.pY+i,o.pZ+i},{a.pX+i,a.pY+i,a.pZ+i},m,n-i); } }
SIR_MATH_TARGET static SIRBVHPacketMasks sirMathNEON_frustum(const SIRSIMDBoundsPacket& b,const float p[6][4],uint32_t planeMask,uint32_t valid,uint32_t n) noexcept
{
 SIRBVHPacketMasks result{valid,valid};
 for(uint32_t offset=0;offset<n;offset+=4) {
  float data[6][4]{};const float* src[6]={b.pCenterX,b.pCenterY,b.pCenterZ,b.pExtentX,b.pExtentY,b.pExtentZ};
  const uint32_t count=(n-offset<4)?n-offset:4;
  for(uint32_t j=0;j<6;++j) { for(uint32_t k=0;k<count;++k) { data[j][k]=src[j][offset+k]; } }
  const float32x4_t cx=vld1q_f32(data[0]),cy=vld1q_f32(data[1]),cz=vld1q_f32(data[2]),ex=vld1q_f32(data[3]),ey=vld1q_f32(data[4]),ez=vld1q_f32(data[5]);
  for(uint32_t j=0;j<6;++j) {
   if(!(planeMask&(1u<<j))) { continue; }
   const float32x4_t nx=vdupq_n_f32(p[j][0]),ny=vdupq_n_f32(p[j][1]),nz=vdupq_n_f32(p[j][2]);
   const float32x4_t x=vmulq_f32(nx,cx),y=vmulq_f32(ny,cy),z=vmulq_f32(nz,cz);
   const float32x4_t s=vaddq_f32(vaddq_f32(vaddq_f32(x,y),z),vdupq_n_f32(p[j][3]));
   const float32x4_t r=vaddq_f32(vaddq_f32(vmulq_f32(vabsq_f32(nx),ex),vmulq_f32(vabsq_f32(ny),ey)),vmulq_f32(vabsq_f32(nz),ez));
   const float32x4_t mag=vaddq_f32(vaddq_f32(vaddq_f32(vaddq_f32(vabsq_f32(x),vabsq_f32(y)),vabsq_f32(z)),vdupq_n_f32(std::fabs(p[j][3]))),r);
   float distances[4],radii[4],magnitudes[4];vst1q_f32(distances,s);vst1q_f32(radii,r);vst1q_f32(magnitudes,mag);
   for(uint32_t k=0;k<count;++k) { const uint32_t bit=1u<<(offset+k);if(!(result.nCandidates&bit)) { continue; }const float d=distances[k],radius=radii[k],m=magnitudes[k];const float margin=m*2e-6f+1e-35f;
    if(std::isfinite(m)&&std::isfinite(d)&&std::isfinite(radius)) { if(d+radius<-margin) { result.nCandidates&=~bit;result.nFullyInside&=~bit;continue; }if(d-radius>=margin) { continue; } }
    const SIRBVHPacketMasks exact=sirSIMDFrustumScalar(b,p,1u<<j,bit,n);if(!(exact.nCandidates&bit)) { result.nCandidates&=~bit; }if(!(exact.nFullyInside&bit)) { result.nFullyInside&=~bit; }
   }
  }
 }return result;
}
// Packet computations use binary64 to match the scalar conservative slab tests.
SIR_MATH_TARGET static uint32_t sirMathNEON_aabb(const SIRSIMDBoundsPacket& b,const SIRSIMDBoxQuery& q,uint32_t valid,uint32_t n) noexcept
{
 uint32_t mask=valid;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};
 for(uint32_t offset=0;offset<n;offset+=2) { const uint32_t count=n-offset<2?n-offset:2;
  for(uint32_t axis=0;axis<3;++axis) { double centers[2]{},extents[2]{},lo[2],hi[2];for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const float64x2_t cv=vld1q_f64(centers),ev=vld1q_f64(extents);vst1q_f64(lo,vsubq_f64(cv,ev));vst1q_f64(hi,vaddq_f64(cv,ev));
   for(uint32_t j=0;j<count;++j) { if(hi[j]<q.szMin[axis]||lo[j]>q.szMax[axis]) { mask&=~(1u<<(offset+j)); } }
  }
 }return mask;
}
SIR_MATH_TARGET static uint32_t sirMathNEON_sphere(const SIRSIMDBoundsPacket& b,const SIRSIMDSphereQuery& q,uint32_t valid,uint32_t n) noexcept
{
 uint32_t mask=valid;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};const double radius2=double(q.fRadius)*q.fRadius;
 for(uint32_t offset=0;offset<n;offset+=2) { const uint32_t count=n-offset<2?n-offset:2;float64x2_t d2=vdupq_n_f64(0.0);
  for(uint32_t axis=0;axis<3;++axis) { double centers[2]{},extents[2]{};for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const float64x2_t cv=vld1q_f64(centers),ev=vld1q_f64(extents),qv=vdupq_n_f64(q.szCenter[axis]);const float64x2_t delta=vmaxq_f64(vsubq_f64(qv,cv),vsubq_f64(cv,qv));const float64x2_t distance=vmaxq_f64(vsubq_f64(delta,ev),vdupq_n_f64(0.0));d2=vaddq_f64(d2,vmulq_f64(distance,distance));
  }double dist[2];vst1q_f64(dist,d2);for(uint32_t j=0;j<count;++j) { if(dist[j]>radius2) { mask&=~(1u<<(offset+j)); } }
 }return mask;
}
SIR_MATH_TARGET static SIRBVHRayPacketResult sirMathNEON_ray(const SIRSIMDBoundsPacket& b,const SIRSIMDRayQuery& q,uint32_t valid,uint32_t n) noexcept
{
 SIRBVHRayPacketResult result{valid,{}};const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};for(uint32_t i=0;i<8;++i) { result.szEntry[i]=std::numeric_limits<float>::infinity(); }
 for(uint32_t offset=0;offset<n;offset+=2) { const uint32_t count=n-offset<2?n-offset:2;float64x2_t lo=vdupq_n_f64(q.fMin),hi=vdupq_n_f64(q.fMax);
  for(uint32_t axis=0;axis<3;++axis) { double centers[2]{},extents[2]{};for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const float64x2_t cv=vld1q_f64(centers),ev=vld1q_f64(extents);const float64x2_t low=vsubq_f64(cv,ev),high=vaddq_f64(cv,ev);const float64x2_t origin=vdupq_n_f64(q.szOrigin[axis]);
   if(q.szDirection[axis]==0) { double l[2],h[2];vst1q_f64(l,low);vst1q_f64(h,high);for(uint32_t j=0;j<count;++j) { if(q.szOrigin[axis]<l[j]||q.szOrigin[axis]>h[j]) { result.nCandidates&=~(1u<<(offset+j)); } }continue; }
   const float64x2_t direction=vdupq_n_f64(q.szDirection[axis]);const float64x2_t a=vdivq_f64(vsubq_f64(low,origin),direction),z=vdivq_f64(vsubq_f64(high,origin),direction);lo=vmaxq_f64(lo,vminq_f64(a,z));hi=vminq_f64(hi,vmaxq_f64(a,z));
  }double entries[2],exits[2];vst1q_f64(entries,lo);vst1q_f64(exits,hi);for(uint32_t j=0;j<count;++j) { const uint32_t bit=1u<<(offset+j);if(entries[j]>exits[j]) { result.nCandidates&=~bit; }if(result.nCandidates&bit) { result.szEntry[offset+j]=float(entries[j]); } }
 }return result;
}
SIR_MATH_TARGET static void sirMathNEON_fma(float* pOut,const float* pA,const float* pB,const float* pC,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  vst1q_f32(pOut+i,vfmaq_f32(vld1q_f32(pC+i),vld1q_f32(pA+i),vld1q_f32(pB+i)));
 }
 if(i<nCount) { sirSIMDScalar_fma(pOut+i,pA+i,pB+i,pC+i,nCount-i); }
}
SIR_MATH_TARGET static void sirMathNEON_negativeMultiplySubtract(float* pOut,const float* pA,const float* pB,const float* pC,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  vst1q_f32(pOut+i,vfmsq_f32(vld1q_f32(pC+i),vld1q_f32(pA+i),vld1q_f32(pB+i)));
 }
 if(i<nCount) { sirSIMDScalar_negativeMultiplySubtract(pOut+i,pA+i,pB+i,pC+i,nCount-i); }
}
SIR_MATH_TARGET static void sirMathNEON_normalize3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  const float32x4_t x=vld1q_f32(a.pX+i),y=vld1q_f32(a.pY+i),z=vld1q_f32(a.pZ+i);
  const float32x4_t squared=vaddq_f32(vaddq_f32(vmulq_f32(x,x),vmulq_f32(y,y)),vmulq_f32(z,z));
  float lengths[4],ox[4],oy[4],oz[4];
  vst1q_f32(lengths,squared);const float32x4_t length=vsqrtq_f32(squared);
  vst1q_f32(ox,vdivq_f32(x,length));vst1q_f32(oy,vdivq_f32(y,length));vst1q_f32(oz,vdivq_f32(z,length));
  for(uint32_t j=0;j<4;++j) {
   if(!std::isnormal(lengths[j])) { sirSIMDNormalize3Lane(o,a,i+j);continue; }
   o.pX[i+j]=ox[j];o.pY[i+j]=oy[j];o.pZ[i+j]=oz[j];
  }
 }
 for(;i<nCount;++i) { sirSIMDNormalize3Lane(o,a,i); }
}
SIR_MATH_TARGET static void sirMathNEON_dot4(float* o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  float32x4_t result=vmulq_f32(vld1q_f32(a.szComponents[0]+i),vld1q_f32(b.szComponents[0]+i));
  for(uint32_t k=1;k<4;++k) { result=vaddq_f32(result,vmulq_f32(vld1q_f32(a.szComponents[k]+i),vld1q_f32(b.szComponents[k]+i))); }
  vst1q_f32(o+i,result);
 }
 for(;i<nCount;++i) { sirSIMDDot4Lane(o,a,b,i); }
}
SIR_MATH_TARGET static void sirMathNEON_quaternionMultiply(const SIRSIMDVec4Stream& o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  const float32x4_t ax=vld1q_f32(a.szComponents[0]+i),ay=vld1q_f32(a.szComponents[1]+i),az=vld1q_f32(a.szComponents[2]+i),aw=vld1q_f32(a.szComponents[3]+i);
  const float32x4_t bx=vld1q_f32(b.szComponents[0]+i),by=vld1q_f32(b.szComponents[1]+i),bz=vld1q_f32(b.szComponents[2]+i),bw=vld1q_f32(b.szComponents[3]+i);
  vst1q_f32(o.szComponents[0]+i,vsubq_f32(vaddq_f32(vaddq_f32(vmulq_f32(aw,bx),vmulq_f32(ax,bw)),vmulq_f32(ay,bz)),vmulq_f32(az,by)));
  vst1q_f32(o.szComponents[1]+i,vaddq_f32(vaddq_f32(vsubq_f32(vmulq_f32(aw,by),vmulq_f32(ax,bz)),vmulq_f32(ay,bw)),vmulq_f32(az,bx)));
  vst1q_f32(o.szComponents[2]+i,vaddq_f32(vsubq_f32(vaddq_f32(vmulq_f32(aw,bz),vmulq_f32(ax,by)),vmulq_f32(ay,bx)),vmulq_f32(az,bw)));
  vst1q_f32(o.szComponents[3]+i,vsubq_f32(vsubq_f32(vsubq_f32(vmulq_f32(aw,bw),vmulq_f32(ax,bx)),vmulq_f32(ay,by)),vmulq_f32(az,bz)));
 }
 for(;i<nCount;++i) { sirSIMDQuaternionMultiplyLane(o,a,b,i); }
}
SIR_MATH_TARGET static void sirMathNEON_matrixMultiply4(const SIRSIMDMatrix4Stream& o,const SIRSIMDConstMatrix4Stream& a,const SIRSIMDConstMatrix4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  for(uint32_t r=0;r<4;++r) { for(uint32_t c=0;c<4;++c) {
   float32x4_t sum=vmulq_f32(vld1q_f32(a.szElements[r*4]+i),vld1q_f32(b.szElements[c]+i));
   for(uint32_t k=1;k<4;++k) { sum=vaddq_f32(sum,vmulq_f32(vld1q_f32(a.szElements[r*4+k]+i),vld1q_f32(b.szElements[k*4+c]+i))); }
   vst1q_f32(o.szElements[r*4+c]+i,sum);
  } }
 }
 for(;i<nCount;++i) { sirSIMDMatrixMultiply4Lane(o,a,b,i); }
}
static uint32_t quantizedOverlapNEON(const uint16_t b[6][8],const uint16_t* lo,const uint16_t* hi,uint32_t valid) noexcept
{
 uint16x8_t rejected=vdupq_n_u16(0);
 for(uint32_t a=0;a<3;++a) {
  rejected=vorrq_u16(rejected,vorrq_u16(vcgtq_u16(vld1q_u16(b[2*a]),vdupq_n_u16(hi[a])),vcgtq_u16(vdupq_n_u16(lo[a]),vld1q_u16(b[2*a+1]))));
 }
 uint16_t lanes[8]; vst1q_u16(lanes,rejected);
 for(uint32_t i=0;i<8;++i) { if(lanes[i]) { valid&=~(1u<<i); } }
 return valid&255u;
}
template<SIRSIMDF64UnaryOperation Op> static void numericNEONF64UnaryOp(double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	uint32_t i=0;
	for(;nCount-i>=2;i+=2) {
		const float64x2_t v=vld1q_f64(pIn+i);
		float64x2_t result;
		if constexpr(Op==SIRSIMDF64UnaryOperation::Sqrt) { result=vsqrtq_f64(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Reciprocal) { result=vdivq_f64(vdupq_n_f64(1.0),v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::InverseSqrt) { result=vdivq_f64(vdupq_n_f64(1.0),vsqrtq_f64(v)); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Abs) { result=vabsq_f64(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Negate) { result=vnegq_f64(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Floor) { result=vrndmq_f64(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Ceil) { result=vrndpq_f64(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Trunc) { result=vrndq_f64(v); }
		vst1q_f64(pOut+i,result);
	}
	if(i<nCount) { numericF64UnaryScalarOp<Op>(pOut+i,pIn+i,nCount-i); }
}
static void numericNEONF64Unary(SIRSIMDF64UnaryOperation eOp,double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	switch(eOp) {
	case SIRSIMDF64UnaryOperation::Sqrt: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Sqrt>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Reciprocal: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Reciprocal>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::InverseSqrt: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::InverseSqrt>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Abs: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Abs>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Negate: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Negate>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Floor: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Floor>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Ceil: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Ceil>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Trunc: numericNEONF64UnaryOp<SIRSIMDF64UnaryOperation::Trunc>(pOut,pIn,nCount); return;
	default: numericF64UnaryScalar(eOp,pOut,pIn,nCount); return;
	}
}
template<SIRSIMDF64BinaryOperation Op> static void numericNEONF64BinaryOp(const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	uint32_t i=0;
	const uint32_t nCount=rStream.nCount;
	for(;nCount-i>=2;i+=2) {
		const float64x2_t a=vld1q_f64(rStream.pLeft+i);
		const float64x2_t b=vld1q_f64(rStream.pRight+i);
		float64x2_t result;
		if constexpr(Op==SIRSIMDF64BinaryOperation::Add) { result=vaddq_f64(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Subtract) { result=vsubq_f64(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Multiply) { result=vmulq_f64(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Divide) { result=vdivq_f64(a,b); }
		vst1q_f64(rStream.pOutput+i,result);
	}
	if(i<nCount) { numericF64BinaryScalarOp<Op>({rStream.pOutput+i,rStream.pLeft+i,rStream.pRight+i,nCount-i}); }
}
static void numericNEONF64Binary(SIRSIMDF64BinaryOperation eOp,const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	switch(eOp) {
	case SIRSIMDF64BinaryOperation::Add: numericNEONF64BinaryOp<SIRSIMDF64BinaryOperation::Add>(rStream); return;
	case SIRSIMDF64BinaryOperation::Subtract: numericNEONF64BinaryOp<SIRSIMDF64BinaryOperation::Subtract>(rStream); return;
	case SIRSIMDF64BinaryOperation::Multiply: numericNEONF64BinaryOp<SIRSIMDF64BinaryOperation::Multiply>(rStream); return;
	case SIRSIMDF64BinaryOperation::Divide: numericNEONF64BinaryOp<SIRSIMDF64BinaryOperation::Divide>(rStream); return;
	default: numericF64BinaryScalar(eOp,rStream); return;
	}
}
static SIRSIMDNumericKernelTable getNEONNumericKernels(void) noexcept
{
	SIRSIMDNumericKernelTable table=getScalarNumericKernels();
	table.unary64=numericNEONF64Unary;
	table.binary64=numericNEONF64Binary;
	return table;
}
const SIRSIMDMathKernelTable& sirGetNEONMathKernels(void) noexcept
{
 static const SIRSIMDMathKernelTable s_Table={SIRSIMDBackend::NEON,
  sirMathNEON_sqrt,
  sirMathNEON_reciprocal,
  sirMathNEON_inverseSqrt,
  sirMathNEON_abs,
  sirMathNEON_negate,
  sirMathNEON_floor,
  sirMathNEON_ceil,
  sirMathNEON_trunc,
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
  sirMathNEON_add,
  sirMathNEON_subtract,
  sirMathNEON_multiply,
  sirMathNEON_divide,
  sirSIMDScalar_min,
  sirSIMDScalar_max,
  sirSIMDScalar_remainder,
  sirSIMDScalar_mod,
  sirSIMDScalar_pow,
  sirSIMDScalar_atan2,
  sirMathNEON_fma,
  sirMathNEON_lerp,
  sirMathNEON_negativeMultiplySubtract,
  sirMathNEON_dot3,
  sirMathNEON_cross3,
  sirMathNEON_transform3,
  sirMathNEON_frustum,
  sirMathNEON_aabb,
  sirMathNEON_sphere,
  sirMathNEON_ray,
  sirMathNEON_normalize3,
  sirMathNEON_dot4,
  sirMathNEON_quaternionMultiply,
  sirMathNEON_matrixMultiply4,
  quantizedOverlapNEON,
  getNEONNumericKernels(),
 };
 return s_Table;
}
#undef SIR_MATH_TARGET
#endif
