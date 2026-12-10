// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#include <Core/SIMD/Backends/Scalar/SIRSIMDMathScalarOps.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDNumericScalar.h>
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#include <immintrin.h>
#if defined(__GNUC__) || defined(__clang__)
#define SIR_MATH_TARGET __attribute__((target("sse2")))
#else
#define SIR_MATH_TARGET
#endif
SIR_MATH_TARGET static void sirMathSSE2_add(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);const __m128 b=_mm_loadu_ps(pB+i);_mm_storeu_ps(out+i,_mm_add_ps(a,b)); } if(i<n) { sirSIMDScalar_add(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_subtract(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);const __m128 b=_mm_loadu_ps(pB+i);_mm_storeu_ps(out+i,_mm_sub_ps(a,b)); } if(i<n) { sirSIMDScalar_subtract(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_multiply(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);const __m128 b=_mm_loadu_ps(pB+i);_mm_storeu_ps(out+i,_mm_mul_ps(a,b)); } if(i<n) { sirSIMDScalar_multiply(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_divide(float* out,const float* pA,const float* pB,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);const __m128 b=_mm_loadu_ps(pB+i);_mm_storeu_ps(out+i,_mm_div_ps(a,b)); } if(i<n) { sirSIMDScalar_divide(out+i,pA+i,pB+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_sqrt(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);_mm_storeu_ps(out+i,_mm_sqrt_ps(a)); } if(i<n) { sirSIMDScalar_sqrt(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_reciprocal(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);_mm_storeu_ps(out+i,_mm_div_ps(_mm_set1_ps(1.0f),a)); } if(i<n) { sirSIMDScalar_reciprocal(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_inverseSqrt(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);_mm_storeu_ps(out+i,_mm_div_ps(_mm_set1_ps(1.0f),_mm_sqrt_ps(a))); } if(i<n) { sirSIMDScalar_inverseSqrt(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_lerp(float* out,const float* pA,const float* pB,const float* pC,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);const __m128 b=_mm_loadu_ps(pB+i);const __m128 c=_mm_loadu_ps(pC+i);_mm_storeu_ps(out+i,_mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(b,a),c))); } if(i<n) { sirSIMDScalar_lerp(out+i,pA+i,pB+i,pC+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_abs(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);_mm_storeu_ps(out+i,_mm_andnot_ps(_mm_set1_ps(-0.0f),a)); } if(i<n) { sirSIMDScalar_abs(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_negate(float* out,const float* pA,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 a=_mm_loadu_ps(pA+i);_mm_storeu_ps(out+i,_mm_xor_ps(_mm_set1_ps(-0.0f),a)); } if(i<n) { sirSIMDScalar_negate(out+i,pA+i,n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_dot3(float* o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { _mm_storeu_ps(o+i,_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(a.pX+i),_mm_loadu_ps(b.pX+i)),_mm_mul_ps(_mm_loadu_ps(a.pY+i),_mm_loadu_ps(b.pY+i))),_mm_mul_ps(_mm_loadu_ps(a.pZ+i),_mm_loadu_ps(b.pZ+i)))); } if(i<n) { sirSIMDDot3Scalar(o+i,{a.pX+i,a.pY+i,a.pZ+i},{b.pX+i,b.pY+i,b.pZ+i},n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_cross3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const SIRSIMDConstVec3Stream& b,uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 ax=_mm_loadu_ps(a.pX+i),ay=_mm_loadu_ps(a.pY+i),az=_mm_loadu_ps(a.pZ+i),bx=_mm_loadu_ps(b.pX+i),by=_mm_loadu_ps(b.pY+i),bz=_mm_loadu_ps(b.pZ+i);_mm_storeu_ps(o.pX+i,_mm_sub_ps(_mm_mul_ps(ay,bz),_mm_mul_ps(az,by)));_mm_storeu_ps(o.pY+i,_mm_sub_ps(_mm_mul_ps(az,bx),_mm_mul_ps(ax,bz)));_mm_storeu_ps(o.pZ+i,_mm_sub_ps(_mm_mul_ps(ax,by),_mm_mul_ps(ay,bx))); } if(i<n) { sirSIMDCross3Scalar({o.pX+i,o.pY+i,o.pZ+i},{a.pX+i,a.pY+i,a.pZ+i},{b.pX+i,b.pY+i,b.pZ+i},n-i); } }
SIR_MATH_TARGET static void sirMathSSE2_transform3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,const float m[3][4],uint32_t n) noexcept { uint32_t i=0;for(;n-i>=4;i+=4) { const __m128 x=_mm_loadu_ps(a.pX+i),y=_mm_loadu_ps(a.pY+i),z=_mm_loadu_ps(a.pZ+i);float* dest[3]={o.pX,o.pY,o.pZ};for(uint32_t j=0;j<3;++j) { _mm_storeu_ps(dest[j]+i,_mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(x,_mm_set1_ps(m[j][0])),_mm_mul_ps(y,_mm_set1_ps(m[j][1]))),_mm_mul_ps(z,_mm_set1_ps(m[j][2]))),_mm_set1_ps(m[j][3]))); } } if(i<n) { sirSIMDTransform3Scalar({o.pX+i,o.pY+i,o.pZ+i},{a.pX+i,a.pY+i,a.pZ+i},m,n-i); } }
SIR_MATH_TARGET static SIRBVHPacketMasks sirMathSSE2_frustum(const SIRSIMDBoundsPacket& b,const float p[6][4],uint32_t planeMask,uint32_t valid,uint32_t n) noexcept
{
 SIRBVHPacketMasks result{valid,valid};
 for(uint32_t offset=0;offset<n;offset+=4) {
  float data[6][4]{};const float* src[6]={b.pCenterX,b.pCenterY,b.pCenterZ,b.pExtentX,b.pExtentY,b.pExtentZ};
  const uint32_t count=(n-offset<4)?n-offset:4;
  for(uint32_t j=0;j<6;++j) { for(uint32_t k=0;k<count;++k) { data[j][k]=src[j][offset+k]; } }
  const __m128 cx=_mm_loadu_ps(data[0]),cy=_mm_loadu_ps(data[1]),cz=_mm_loadu_ps(data[2]),ex=_mm_loadu_ps(data[3]),ey=_mm_loadu_ps(data[4]),ez=_mm_loadu_ps(data[5]);
  for(uint32_t j=0;j<6;++j) {
   if(!(planeMask&(1u<<j))) { continue; }
   const __m128 nx=_mm_set1_ps(p[j][0]),ny=_mm_set1_ps(p[j][1]),nz=_mm_set1_ps(p[j][2]);
   const __m128 x=_mm_mul_ps(nx,cx),y=_mm_mul_ps(ny,cy),z=_mm_mul_ps(nz,cz);
   const __m128 s=_mm_add_ps(_mm_add_ps(_mm_add_ps(x,y),z),_mm_set1_ps(p[j][3]));
   const __m128 r=_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),nx),ex),_mm_mul_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),ny),ey)),_mm_mul_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),nz),ez));
   const __m128 mag=_mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),x),_mm_andnot_ps(_mm_set1_ps(-0.0f),y)),_mm_andnot_ps(_mm_set1_ps(-0.0f),z)),_mm_set1_ps(std::fabs(p[j][3]))),r);
   float distances[4],radii[4],magnitudes[4];_mm_storeu_ps(distances,s);_mm_storeu_ps(radii,r);_mm_storeu_ps(magnitudes,mag);
   for(uint32_t k=0;k<count;++k) { const uint32_t bit=1u<<(offset+k);if(!(result.nCandidates&bit)) { continue; }const float d=distances[k],radius=radii[k],m=magnitudes[k];const float margin=m*2e-6f+1e-35f;
    if(std::isfinite(m)&&std::isfinite(d)&&std::isfinite(radius)) { if(d+radius<-margin) { result.nCandidates&=~bit;result.nFullyInside&=~bit;continue; }if(d-radius>=margin) { continue; } }
    const SIRBVHPacketMasks exact=sirSIMDFrustumScalar(b,p,1u<<j,bit,n);if(!(exact.nCandidates&bit)) { result.nCandidates&=~bit; }if(!(exact.nFullyInside&bit)) { result.nFullyInside&=~bit; }
   }
  }
 }return result;
}
// Packet computations use binary64 to match the scalar conservative slab tests.
SIR_MATH_TARGET static uint32_t sirMathSSE2_aabb(const SIRSIMDBoundsPacket& b,const SIRSIMDBoxQuery& q,uint32_t valid,uint32_t n) noexcept
{
 uint32_t mask=valid;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};
 for(uint32_t offset=0;offset<n;offset+=2) { const uint32_t count=n-offset<2?n-offset:2;
  for(uint32_t axis=0;axis<3;++axis) { double centers[2]{},extents[2]{},lo[2],hi[2];for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const __m128d cv=_mm_loadu_pd(centers),ev=_mm_loadu_pd(extents);_mm_storeu_pd(lo,_mm_sub_pd(cv,ev));_mm_storeu_pd(hi,_mm_add_pd(cv,ev));
   for(uint32_t j=0;j<count;++j) { if(hi[j]<q.szMin[axis]||lo[j]>q.szMax[axis]) { mask&=~(1u<<(offset+j)); } }
  }
 }return mask;
}
SIR_MATH_TARGET static uint32_t sirMathSSE2_sphere(const SIRSIMDBoundsPacket& b,const SIRSIMDSphereQuery& q,uint32_t valid,uint32_t n) noexcept
{
 uint32_t mask=valid;const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};const double radius2=double(q.fRadius)*q.fRadius;
 for(uint32_t offset=0;offset<n;offset+=2) { const uint32_t count=n-offset<2?n-offset:2;__m128d d2=_mm_set1_pd(0.0);
  for(uint32_t axis=0;axis<3;++axis) { double centers[2]{},extents[2]{};for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const __m128d cv=_mm_loadu_pd(centers),ev=_mm_loadu_pd(extents),qv=_mm_set1_pd(q.szCenter[axis]);const __m128d delta=_mm_max_pd(_mm_sub_pd(qv,cv),_mm_sub_pd(cv,qv));const __m128d distance=_mm_max_pd(_mm_sub_pd(delta,ev),_mm_set1_pd(0.0));d2=_mm_add_pd(d2,_mm_mul_pd(distance,distance));
  }double dist[2];_mm_storeu_pd(dist,d2);for(uint32_t j=0;j<count;++j) { if(dist[j]>radius2) { mask&=~(1u<<(offset+j)); } }
 }return mask;
}
SIR_MATH_TARGET static SIRBVHRayPacketResult sirMathSSE2_ray(const SIRSIMDBoundsPacket& b,const SIRSIMDRayQuery& q,uint32_t valid,uint32_t n) noexcept
{
 SIRBVHRayPacketResult result{valid,{}};const float* c[3]={b.pCenterX,b.pCenterY,b.pCenterZ};const float* e[3]={b.pExtentX,b.pExtentY,b.pExtentZ};for(uint32_t i=0;i<8;++i) { result.szEntry[i]=std::numeric_limits<float>::infinity(); }
 for(uint32_t offset=0;offset<n;offset+=2) { const uint32_t count=n-offset<2?n-offset:2;__m128d lo=_mm_set1_pd(q.fMin),hi=_mm_set1_pd(q.fMax);
  for(uint32_t axis=0;axis<3;++axis) { double centers[2]{},extents[2]{};for(uint32_t j=0;j<count;++j) { centers[j]=c[axis][offset+j];extents[j]=e[axis][offset+j]; }
   const __m128d cv=_mm_loadu_pd(centers),ev=_mm_loadu_pd(extents);const __m128d low=_mm_sub_pd(cv,ev),high=_mm_add_pd(cv,ev);const __m128d origin=_mm_set1_pd(q.szOrigin[axis]);
   if(q.szDirection[axis]==0) { double l[2],h[2];_mm_storeu_pd(l,low);_mm_storeu_pd(h,high);for(uint32_t j=0;j<count;++j) { if(q.szOrigin[axis]<l[j]||q.szOrigin[axis]>h[j]) { result.nCandidates&=~(1u<<(offset+j)); } }continue; }
   const __m128d direction=_mm_set1_pd(q.szDirection[axis]);const __m128d a=_mm_div_pd(_mm_sub_pd(low,origin),direction),z=_mm_div_pd(_mm_sub_pd(high,origin),direction);lo=_mm_max_pd(lo,_mm_min_pd(a,z));hi=_mm_min_pd(hi,_mm_max_pd(a,z));
  }double entries[2],exits[2];_mm_storeu_pd(entries,lo);_mm_storeu_pd(exits,hi);for(uint32_t j=0;j<count;++j) { const uint32_t bit=1u<<(offset+j);if(entries[j]>exits[j]) { result.nCandidates&=~bit; }if(result.nCandidates&bit) { result.szEntry[offset+j]=float(entries[j]); } }
 }return result;
}
SIR_MATH_TARGET static void sirMathSSE2_normalize3(const SIRSIMDVec3Stream& o,const SIRSIMDConstVec3Stream& a,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  const __m128 x=_mm_loadu_ps(a.pX+i),y=_mm_loadu_ps(a.pY+i),z=_mm_loadu_ps(a.pZ+i);
  const __m128 squared=_mm_add_ps(_mm_add_ps(_mm_mul_ps(x,x),_mm_mul_ps(y,y)),_mm_mul_ps(z,z));
  float lengths[4],ox[4],oy[4],oz[4];
  _mm_storeu_ps(lengths,squared);const __m128 length=_mm_sqrt_ps(squared);
  _mm_storeu_ps(ox,_mm_div_ps(x,length));_mm_storeu_ps(oy,_mm_div_ps(y,length));_mm_storeu_ps(oz,_mm_div_ps(z,length));
  for(uint32_t j=0;j<4;++j) {
   if(!std::isnormal(lengths[j])) { sirSIMDNormalize3Lane(o,a,i+j);continue; }
   o.pX[i+j]=ox[j];o.pY[i+j]=oy[j];o.pZ[i+j]=oz[j];
  }
 }
 for(;i<nCount;++i) { sirSIMDNormalize3Lane(o,a,i); }
}
SIR_MATH_TARGET static void sirMathSSE2_dot4(float* o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  __m128 result=_mm_mul_ps(_mm_loadu_ps(a.szComponents[0]+i),_mm_loadu_ps(b.szComponents[0]+i));
  for(uint32_t k=1;k<4;++k) { result=_mm_add_ps(result,_mm_mul_ps(_mm_loadu_ps(a.szComponents[k]+i),_mm_loadu_ps(b.szComponents[k]+i))); }
  _mm_storeu_ps(o+i,result);
 }
 for(;i<nCount;++i) { sirSIMDDot4Lane(o,a,b,i); }
}
SIR_MATH_TARGET static void sirMathSSE2_quaternionMultiply(const SIRSIMDVec4Stream& o,const SIRSIMDConstVec4Stream& a,const SIRSIMDConstVec4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  const __m128 ax=_mm_loadu_ps(a.szComponents[0]+i),ay=_mm_loadu_ps(a.szComponents[1]+i),az=_mm_loadu_ps(a.szComponents[2]+i),aw=_mm_loadu_ps(a.szComponents[3]+i);
  const __m128 bx=_mm_loadu_ps(b.szComponents[0]+i),by=_mm_loadu_ps(b.szComponents[1]+i),bz=_mm_loadu_ps(b.szComponents[2]+i),bw=_mm_loadu_ps(b.szComponents[3]+i);
  _mm_storeu_ps(o.szComponents[0]+i,_mm_sub_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(aw,bx),_mm_mul_ps(ax,bw)),_mm_mul_ps(ay,bz)),_mm_mul_ps(az,by)));
  _mm_storeu_ps(o.szComponents[1]+i,_mm_add_ps(_mm_add_ps(_mm_sub_ps(_mm_mul_ps(aw,by),_mm_mul_ps(ax,bz)),_mm_mul_ps(ay,bw)),_mm_mul_ps(az,bx)));
  _mm_storeu_ps(o.szComponents[2]+i,_mm_add_ps(_mm_sub_ps(_mm_add_ps(_mm_mul_ps(aw,bz),_mm_mul_ps(ax,by)),_mm_mul_ps(ay,bx)),_mm_mul_ps(az,bw)));
  _mm_storeu_ps(o.szComponents[3]+i,_mm_sub_ps(_mm_sub_ps(_mm_sub_ps(_mm_mul_ps(aw,bw),_mm_mul_ps(ax,bx)),_mm_mul_ps(ay,by)),_mm_mul_ps(az,bz)));
 }
 for(;i<nCount;++i) { sirSIMDQuaternionMultiplyLane(o,a,b,i); }
}
SIR_MATH_TARGET static void sirMathSSE2_matrixMultiply4(const SIRSIMDMatrix4Stream& o,const SIRSIMDConstMatrix4Stream& a,const SIRSIMDConstMatrix4Stream& b,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  for(uint32_t r=0;r<4;++r) { for(uint32_t c=0;c<4;++c) {
   __m128 sum=_mm_mul_ps(_mm_loadu_ps(a.szElements[r*4]+i),_mm_loadu_ps(b.szElements[c]+i));
   for(uint32_t k=1;k<4;++k) { sum=_mm_add_ps(sum,_mm_mul_ps(_mm_loadu_ps(a.szElements[r*4+k]+i),_mm_loadu_ps(b.szElements[k*4+c]+i))); }
   _mm_storeu_ps(o.szElements[r*4+c]+i,sum);
  } }
 }
 for(;i<nCount;++i) { sirSIMDMatrixMultiply4Lane(o,a,b,i); }
}
SIR_MATH_TARGET uint32_t quantizedOverlapSSE2(const uint16_t b[6][8],const uint16_t* lo,const uint16_t* hi,uint32_t valid) noexcept
{
 const __m128i sign=_mm_set1_epi16(-32768);
 __m128i rejected=_mm_setzero_si128();
 for(uint32_t a=0;a<3;++a) {
  const __m128i minB=_mm_xor_si128(_mm_loadu_si128(reinterpret_cast<const __m128i*>(b[2*a])),sign);
  const __m128i maxB=_mm_xor_si128(_mm_loadu_si128(reinterpret_cast<const __m128i*>(b[2*a+1])),sign);
  const __m128i minQ=_mm_set1_epi16(int16_t(int32_t(lo[a])-32768));
  const __m128i maxQ=_mm_set1_epi16(int16_t(int32_t(hi[a])-32768));
  rejected=_mm_or_si128(rejected,_mm_or_si128(_mm_cmpgt_epi16(minB,maxQ),_mm_cmpgt_epi16(minQ,maxB)));
 }
 const uint32_t bits=uint32_t(_mm_movemask_epi8(rejected));
 for(uint32_t i=0;i<8;++i) { if(bits&(1u<<(i*2))) { valid&=~(1u<<i); } }
 return valid&255u;
}
template<SIRSIMDF64UnaryOperation Op> SIR_MATH_TARGET static void numericSSE2F64UnaryOp(double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	uint32_t i=0;
	for(;nCount-i>=2;i+=2) {
		const __m128d v=_mm_loadu_pd(pIn+i);
		__m128d result;
		if constexpr(Op==SIRSIMDF64UnaryOperation::Sqrt) { result=_mm_sqrt_pd(v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Reciprocal) { result=_mm_div_pd(_mm_set1_pd(1.0),v); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::InverseSqrt) { result=_mm_div_pd(_mm_set1_pd(1.0),_mm_sqrt_pd(v)); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Negate) { result=_mm_xor_pd(v,_mm_set1_pd(-0.0)); }
		else if constexpr(Op==SIRSIMDF64UnaryOperation::Abs) { result=_mm_andnot_pd(_mm_set1_pd(-0.0),v); }
		_mm_storeu_pd(pOut+i,result);
	}
	if(i<nCount) { numericF64UnaryScalarOp<Op>(pOut+i,pIn+i,nCount-i); }
}
SIR_MATH_TARGET static void numericSSE2F64Unary(SIRSIMDF64UnaryOperation eOp,double* pOut,const double* pIn,uint32_t nCount) noexcept
{
	switch(eOp) {
	case SIRSIMDF64UnaryOperation::Sqrt: numericSSE2F64UnaryOp<SIRSIMDF64UnaryOperation::Sqrt>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Reciprocal: numericSSE2F64UnaryOp<SIRSIMDF64UnaryOperation::Reciprocal>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::InverseSqrt: numericSSE2F64UnaryOp<SIRSIMDF64UnaryOperation::InverseSqrt>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Negate: numericSSE2F64UnaryOp<SIRSIMDF64UnaryOperation::Negate>(pOut,pIn,nCount); return;
	case SIRSIMDF64UnaryOperation::Abs: numericSSE2F64UnaryOp<SIRSIMDF64UnaryOperation::Abs>(pOut,pIn,nCount); return;
	default: numericF64UnaryScalar(eOp,pOut,pIn,nCount); return;
	}
}
template<SIRSIMDF64BinaryOperation Op> SIR_MATH_TARGET static void numericSSE2F64BinaryOp(const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	uint32_t i=0;
	const uint32_t nCount=rStream.nCount;
	for(;nCount-i>=2;i+=2) {
		const __m128d a=_mm_loadu_pd(rStream.pLeft+i);
		const __m128d b=_mm_loadu_pd(rStream.pRight+i);
		__m128d result;
		if constexpr(Op==SIRSIMDF64BinaryOperation::Add) { result=_mm_add_pd(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Subtract) { result=_mm_sub_pd(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Multiply) { result=_mm_mul_pd(a,b); }
		else if constexpr(Op==SIRSIMDF64BinaryOperation::Divide) { result=_mm_div_pd(a,b); }
		_mm_storeu_pd(rStream.pOutput+i,result);
	}
	if(i<nCount) { numericF64BinaryScalarOp<Op>({rStream.pOutput+i,rStream.pLeft+i,rStream.pRight+i,nCount-i}); }
}
SIR_MATH_TARGET static void numericSSE2F64Binary(SIRSIMDF64BinaryOperation eOp,const SIRSIMDBinaryStream<double>& rStream) noexcept
{
	switch(eOp) {
	case SIRSIMDF64BinaryOperation::Add: numericSSE2F64BinaryOp<SIRSIMDF64BinaryOperation::Add>(rStream); return;
	case SIRSIMDF64BinaryOperation::Subtract: numericSSE2F64BinaryOp<SIRSIMDF64BinaryOperation::Subtract>(rStream); return;
	case SIRSIMDF64BinaryOperation::Multiply: numericSSE2F64BinaryOp<SIRSIMDF64BinaryOperation::Multiply>(rStream); return;
	case SIRSIMDF64BinaryOperation::Divide: numericSSE2F64BinaryOp<SIRSIMDF64BinaryOperation::Divide>(rStream); return;
	default: numericF64BinaryScalar(eOp,rStream); return;
	}
}
template<typename T,SIRSIMDIntegerOperation Op> SIR_MATH_TARGET static __m128i numericSSE2IntegerPacket(__m128i a,__m128i b) noexcept
{
	constexpr uint32_t WIDTH=sizeof(T)*8;
	if constexpr(Op==SIRSIMDIntegerOperation::Add) {
		if constexpr(WIDTH==8) { return _mm_add_epi8(a,b); }
		else if constexpr(WIDTH==16) { return _mm_add_epi16(a,b); }
		else if constexpr(WIDTH==32) { return _mm_add_epi32(a,b); }
		else { return _mm_add_epi64(a,b); }
	} else if constexpr(Op==SIRSIMDIntegerOperation::Subtract) {
		if constexpr(WIDTH==8) { return _mm_sub_epi8(a,b); }
		else if constexpr(WIDTH==16) { return _mm_sub_epi16(a,b); }
		else if constexpr(WIDTH==32) { return _mm_sub_epi32(a,b); }
		else { return _mm_sub_epi64(a,b); }
	} else if constexpr(Op==SIRSIMDIntegerOperation::Multiply) {
		if constexpr(WIDTH==8) {
			const __m128i zero=_mm_setzero_si128();
			const __m128i mask=_mm_set1_epi16(255);
			const __m128i lo=_mm_and_si128(_mm_mullo_epi16(_mm_unpacklo_epi8(a,zero),_mm_unpacklo_epi8(b,zero)),mask);
			const __m128i hi=_mm_and_si128(_mm_mullo_epi16(_mm_unpackhi_epi8(a,zero),_mm_unpackhi_epi8(b,zero)),mask);
			return _mm_packus_epi16(lo,hi);
		} else if constexpr(WIDTH==16) { return _mm_mullo_epi16(a,b); }
		else if constexpr(WIDTH==32) {
			const __m128i even=_mm_mul_epu32(a,b);
			const __m128i odd=_mm_mul_epu32(_mm_srli_si128(a,4),_mm_srli_si128(b,4));
			return _mm_unpacklo_epi32(_mm_shuffle_epi32(even,_MM_SHUFFLE(2,0,2,0)),_mm_shuffle_epi32(odd,_MM_SHUFFLE(2,0,2,0)));
		} else {
			const __m128i low=_mm_mul_epu32(a,b);
			const __m128i cross=_mm_add_epi64(_mm_mul_epu32(_mm_srli_epi64(a,32),b),_mm_mul_epu32(a,_mm_srli_epi64(b,32)));
			return _mm_add_epi64(low,_mm_slli_epi64(cross,32));
		}
	} else if constexpr(Op==SIRSIMDIntegerOperation::And) { return _mm_and_si128(a,b); }
	else if constexpr(Op==SIRSIMDIntegerOperation::Or) { return _mm_or_si128(a,b); }
	else if constexpr(Op==SIRSIMDIntegerOperation::Xor) { return _mm_xor_si128(a,b); }
	else if constexpr(Op==SIRSIMDIntegerOperation::AndNot) { return _mm_andnot_si128(b,a); }
	else if constexpr(Op==SIRSIMDIntegerOperation::Equal) {
		if constexpr(WIDTH==8) { return _mm_cmpeq_epi8(a,b); }
		else if constexpr(WIDTH==16) { return _mm_cmpeq_epi16(a,b); }
		else if constexpr(WIDTH==32) { return _mm_cmpeq_epi32(a,b); }
		else {
			const __m128i eq=_mm_cmpeq_epi32(a,b);
			return _mm_and_si128(eq,_mm_shuffle_epi32(eq,_MM_SHUFFLE(2,3,0,1)));
		}
	} else {
		constexpr bool bUnsigned=Op==SIRSIMDIntegerOperation::LessUnsigned || Op==SIRSIMDIntegerOperation::MinUnsigned || Op==SIRSIMDIntegerOperation::MaxUnsigned;
		__m128i left=a,right=b;
		if constexpr(bUnsigned) {
			__m128i sign;
			if constexpr(WIDTH==8) { sign=_mm_set1_epi8(INT8_MIN); }
			else if constexpr(WIDTH==16) { sign=_mm_set1_epi16(INT16_MIN); }
			else { sign=_mm_set1_epi32(INT32_MIN); }
			left=_mm_xor_si128(left,sign);
			right=_mm_xor_si128(right,sign);
		}
		__m128i less;
		if constexpr(WIDTH==8) { less=_mm_cmpgt_epi8(right,left); }
		else if constexpr(WIDTH==16) { less=_mm_cmpgt_epi16(right,left); }
		else { less=_mm_cmpgt_epi32(right,left); }
		if constexpr(Op==SIRSIMDIntegerOperation::LessSigned || Op==SIRSIMDIntegerOperation::LessUnsigned) { return less; }
		else if constexpr(Op==SIRSIMDIntegerOperation::MinSigned || Op==SIRSIMDIntegerOperation::MinUnsigned) { return _mm_or_si128(_mm_and_si128(less,a),_mm_andnot_si128(less,b)); }
		else { return _mm_or_si128(_mm_and_si128(less,b),_mm_andnot_si128(less,a)); }
	}
}
template<typename T,SIRSIMDIntegerOperation Op> SIR_MATH_TARGET static void numericSSE2IntegerOp(const SIRSIMDBinaryStream<T>& rStream) noexcept
{
	constexpr bool bCompare=Op==SIRSIMDIntegerOperation::LessSigned || Op==SIRSIMDIntegerOperation::LessUnsigned || Op==SIRSIMDIntegerOperation::MinSigned || Op==SIRSIMDIntegerOperation::MinUnsigned || Op==SIRSIMDIntegerOperation::MaxSigned || Op==SIRSIMDIntegerOperation::MaxUnsigned;
	constexpr bool bShift=Op==SIRSIMDIntegerOperation::ShiftLeft || Op==SIRSIMDIntegerOperation::ShiftRight || Op==SIRSIMDIntegerOperation::ShiftRightSigned;
	if constexpr(bShift || (sizeof(T)==8 && bCompare)) { numericIntegerScalarOp<Op,T>(rStream); }
	else {
		constexpr uint32_t LANES=16/sizeof(T);
		uint32_t i=0;
		for(;rStream.nCount-i>=LANES;i+=LANES) {
			const __m128i a=_mm_loadu_si128(reinterpret_cast<const __m128i*>(rStream.pLeft+i));
			const __m128i b=_mm_loadu_si128(reinterpret_cast<const __m128i*>(rStream.pRight+i));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(rStream.pOutput+i),numericSSE2IntegerPacket<T,Op>(a,b));
		}
		if(i<rStream.nCount) { numericIntegerScalarOp<Op,T>({rStream.pOutput+i,rStream.pLeft+i,rStream.pRight+i,rStream.nCount-i}); }
	}
}
template<typename T> SIR_MATH_TARGET static void numericSSE2Integer(SIRSIMDIntegerOperation eOp,const SIRSIMDBinaryStream<T>& rStream) noexcept
{
	switch(eOp) {
	case SIRSIMDIntegerOperation::Add: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::Add>(rStream); return;
	case SIRSIMDIntegerOperation::Subtract: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::Subtract>(rStream); return;
	case SIRSIMDIntegerOperation::Multiply: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::Multiply>(rStream); return;
	case SIRSIMDIntegerOperation::And: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::And>(rStream); return;
	case SIRSIMDIntegerOperation::Or: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::Or>(rStream); return;
	case SIRSIMDIntegerOperation::Xor: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::Xor>(rStream); return;
	case SIRSIMDIntegerOperation::AndNot: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::AndNot>(rStream); return;
	case SIRSIMDIntegerOperation::Equal: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::Equal>(rStream); return;
	case SIRSIMDIntegerOperation::LessUnsigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::LessUnsigned>(rStream); return;
	case SIRSIMDIntegerOperation::LessSigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::LessSigned>(rStream); return;
	case SIRSIMDIntegerOperation::MinUnsigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::MinUnsigned>(rStream); return;
	case SIRSIMDIntegerOperation::MaxUnsigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::MaxUnsigned>(rStream); return;
	case SIRSIMDIntegerOperation::MinSigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::MinSigned>(rStream); return;
	case SIRSIMDIntegerOperation::MaxSigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::MaxSigned>(rStream); return;
	case SIRSIMDIntegerOperation::ShiftLeft: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::ShiftLeft>(rStream); return;
	case SIRSIMDIntegerOperation::ShiftRight: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::ShiftRight>(rStream); return;
	case SIRSIMDIntegerOperation::ShiftRightSigned: numericSSE2IntegerOp<T,SIRSIMDIntegerOperation::ShiftRightSigned>(rStream); return;
	}
}
SIR_MATH_TARGET static void numericSSE2Encode16(SIRSIMD16BitFloat eFormat,uint16_t* pOut,const float* pIn,uint32_t nCount) noexcept
{
	uint32_t i=0;
	for(;nCount-i>=4;i+=4) {
		const __m128i bits=_mm_castps_si128(_mm_loadu_ps(pIn+i));
		const __m128i magnitude=_mm_and_si128(bits,_mm_set1_epi32(INT32_MAX));
		__m128i result;
		__m128i exceptional;
		if(eFormat==SIRSIMD16BitFloat::BFloat16) {
			const __m128i tie=_mm_and_si128(_mm_srli_epi32(bits,16),_mm_set1_epi32(1));
			result=_mm_srli_epi32(_mm_add_epi32(bits,_mm_add_epi32(_mm_set1_epi32(0x7fff),tie)),16);
			exceptional=_mm_cmpgt_epi32(magnitude,_mm_set1_epi32(0x7f800000));
		} else {
			const __m128i tie=_mm_and_si128(_mm_srli_epi32(magnitude,13),_mm_set1_epi32(1));
			const __m128i rounded=_mm_add_epi32(magnitude,_mm_add_epi32(_mm_set1_epi32(0xfff),tie));
			const __m128i half=_mm_sub_epi32(_mm_srli_epi32(rounded,13),_mm_set1_epi32(0x1c000));
			result=_mm_or_si128(half,_mm_and_si128(_mm_srli_epi32(bits,16),_mm_set1_epi32(0x8000)));
			exceptional=_mm_or_si128(_mm_cmpgt_epi32(_mm_set1_epi32(0x38800000),magnitude),_mm_cmpgt_epi32(magnitude,_mm_set1_epi32(0x477fffff)));
		}
		const __m128i biased=_mm_sub_epi32(result,_mm_set1_epi32(32768));
		const __m128i packed=_mm_xor_si128(_mm_packs_epi32(biased,biased),_mm_set1_epi16(INT16_MIN));
		uint64_t nWord;
		_mm_storel_epi64(reinterpret_cast<__m128i*>(&nWord),packed);
		std::memcpy(pOut+i,&nWord,8);
		const uint32_t nBad=uint32_t(_mm_movemask_ps(_mm_castsi128_ps(exceptional)));
		for(uint32_t j=0;j<4;++j) { if(nBad&(1u<<j)) { numericEncode16Scalar(eFormat,pOut+i+j,pIn+i+j,1); } }
	}
	if(i<nCount) { numericEncode16Scalar(eFormat,pOut+i,pIn+i,nCount-i); }
}
SIR_MATH_TARGET static void numericSSE2Decode16(SIRSIMD16BitFloat eFormat,float* pOut,const uint16_t* pIn,uint32_t nCount) noexcept
{
	uint32_t i=0;
	for(;nCount-i>=4;i+=4) {
		uint64_t nWord;
		std::memcpy(&nWord,pIn+i,8);
		const __m128i bits=_mm_unpacklo_epi16(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&nWord)),_mm_setzero_si128());
		__m128i result,exceptional;
		if(eFormat==SIRSIMD16BitFloat::BFloat16) {
			result=_mm_slli_epi32(bits,16);
			exceptional=_mm_cmpgt_epi32(_mm_and_si128(bits,_mm_set1_epi32(0x7fff)),_mm_set1_epi32(0x7f80));
		} else {
			const __m128i magnitude=_mm_and_si128(bits,_mm_set1_epi32(0x7fff));
			const __m128i sign=_mm_slli_epi32(_mm_and_si128(bits,_mm_set1_epi32(0x8000)),16);
			result=_mm_or_si128(sign,_mm_add_epi32(_mm_slli_epi32(magnitude,13),_mm_set1_epi32(0x38000000)));
			exceptional=_mm_or_si128(_mm_cmpgt_epi32(_mm_set1_epi32(0x400),magnitude),_mm_cmpgt_epi32(magnitude,_mm_set1_epi32(0x7bff)));
		}
		_mm_storeu_ps(pOut+i,_mm_castsi128_ps(result));
		const uint32_t nBad=uint32_t(_mm_movemask_ps(_mm_castsi128_ps(exceptional)));
		for(uint32_t j=0;j<4;++j) { if(nBad&(1u<<j)) { numericDecode16Scalar(eFormat,pOut+i+j,pIn+i+j,1); } }
	}
	if(i<nCount) { numericDecode16Scalar(eFormat,pOut+i,pIn+i,nCount-i); }
}

SIRSIMDNumericKernelTable getSSE2NumericKernels(void) noexcept
{
	return {numericSSE2F64Unary,numericSSE2F64Binary,numericSSE2Integer<uint8_t>,numericSSE2Integer<uint16_t>,numericSSE2Integer<uint32_t>,numericSSE2Integer<uint64_t>,numericSSE2Encode16,numericSSE2Decode16};
}
const SIRSIMDMathKernelTable& sirGetSSE2MathKernels(void) noexcept
{
 static const SIRSIMDMathKernelTable s_Table={SIRSIMDBackend::SSE2,
  sirMathSSE2_sqrt,
  sirMathSSE2_reciprocal,
  sirMathSSE2_inverseSqrt,
  sirMathSSE2_abs,
  sirMathSSE2_negate,
  sirSIMDScalar_floor,
  sirSIMDScalar_ceil,
  sirSIMDScalar_trunc,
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
  sirMathSSE2_add,
  sirMathSSE2_subtract,
  sirMathSSE2_multiply,
  sirMathSSE2_divide,
  sirSIMDScalar_min,
  sirSIMDScalar_max,
  sirSIMDScalar_remainder,
  sirSIMDScalar_mod,
  sirSIMDScalar_pow,
  sirSIMDScalar_atan2,
  sirSIMDScalar_fma,
  sirMathSSE2_lerp,
  sirSIMDScalar_negativeMultiplySubtract,
  sirMathSSE2_dot3,
  sirMathSSE2_cross3,
  sirMathSSE2_transform3,
  sirMathSSE2_frustum,
  sirMathSSE2_aabb,
  sirMathSSE2_sphere,
  sirMathSSE2_ray,
  sirMathSSE2_normalize3,
  sirMathSSE2_dot4,
  sirMathSSE2_quaternionMultiply,
  sirMathSSE2_matrixMultiply4,
  quantizedOverlapSSE2,
  getSSE2NumericKernels(),
 };
 return s_Table;
}
// SSE4.1 extends the SSE2 implementation only where it adds instructions.
#if defined(__GNUC__) || defined(__clang__)
#define SIR_MATH_SSE41_TARGET __attribute__((target("sse4.1")))
#else
#define SIR_MATH_SSE41_TARGET
#endif
SIR_MATH_SSE41_TARGET static void sirMathSSE41_floor(float* pOut,const float* pIn,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  _mm_storeu_ps(pOut+i,_mm_round_ps(_mm_loadu_ps(pIn+i),_MM_FROUND_TO_NEG_INF|_MM_FROUND_NO_EXC));
 }
 if(i<nCount) { sirSIMDScalar_floor(pOut+i,pIn+i,nCount-i); }
}
SIR_MATH_SSE41_TARGET static void sirMathSSE41_ceil(float* pOut,const float* pIn,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  _mm_storeu_ps(pOut+i,_mm_round_ps(_mm_loadu_ps(pIn+i),_MM_FROUND_TO_POS_INF|_MM_FROUND_NO_EXC));
 }
 if(i<nCount) { sirSIMDScalar_ceil(pOut+i,pIn+i,nCount-i); }
}
SIR_MATH_SSE41_TARGET static void sirMathSSE41_trunc(float* pOut,const float* pIn,uint32_t nCount) noexcept
{
 uint32_t i=0;
 for(;nCount-i>=4;i+=4) {
  _mm_storeu_ps(pOut+i,_mm_round_ps(_mm_loadu_ps(pIn+i),_MM_FROUND_TO_ZERO|_MM_FROUND_NO_EXC));
 }
 if(i<nCount) { sirSIMDScalar_trunc(pOut+i,pIn+i,nCount-i); }
}
static SIRSIMDMathKernelTable sirCreateSSE41MathKernels(void) noexcept
{
 SIRSIMDMathKernelTable table=sirGetSSE2MathKernels();
 table.eBackend=SIRSIMDBackend::SSE41;
 table.floor=sirMathSSE41_floor;
 table.ceil=sirMathSSE41_ceil;
 table.trunc=sirMathSSE41_trunc;
 return table;
}
const SIRSIMDMathKernelTable& sirGetSSE41MathKernels(void) noexcept
{
 static const SIRSIMDMathKernelTable table=sirCreateSSE41MathKernels();
 return table;
}
#undef SIR_MATH_SSE41_TARGET
#undef SIR_MATH_TARGET
#endif
