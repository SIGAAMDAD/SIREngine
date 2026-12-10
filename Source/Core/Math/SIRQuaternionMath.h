/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_QUATERNION_MATH_H__
#define __SIR_QUATERNION_MATH_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Math/SIRQuaternion.h>
#include <Core/Math/SIRMathTraits.h>

template<typename T> constexpr SIRQuatBase<T> conjugate(const SIRQuatBase<T>& q) noexcept { return {-q.x,-q.y,-q.z,q.w}; }
template<typename T> bool tryInverse(const SIRQuatBase<T>& q,SIRQuatBase<T>& rOut) noexcept
{
 T fScale=0;
 for (uint32_t i=0;i<4;++i) { const T fValue=std::fabs(q[i]); if (!std::isfinite(fValue)) { return false; } if (fValue>fScale) { fScale=fValue; } }
 if (fScale==0) { return false; }
 const SIRQuatBase<T> scaled=q/fScale;
 const SIRQuatBase<T> result=(conjugate(scaled)/::dot(scaled,scaled))/fScale;
 for (uint32_t i=0;i<4;++i) { if (!std::isfinite(result[i])) { return false; } }
 rOut=result; return true;
}
template<typename T,typename V> SIRQuatBase<T> quaternionFromAxisAngle(const V& rAxis,T fAngle) noexcept
{
 SIRVecBase<T,3> axis=vectorCast<SIRVecBase<T,3>>(rAxis);
 if (!std::isfinite(fAngle) || !tryNormalize(axis,axis)) { return {}; }
 const T fSin=std::sin(fAngle/T(2));
 return {axis[0]*fSin,axis[1]*fSin,axis[2]*fSin,std::cos(fAngle/T(2))};
}
template<typename T> SIRQuatBase<T> quaternionFromEuler(const SIRVecBase<T,3>& rAngles) noexcept
{
 return quaternionFromAxisAngle(SIRVecBase<T,3>(0,0,1),rAngles[2])*quaternionFromAxisAngle(SIRVecBase<T,3>(0,1,0),rAngles[1])*quaternionFromAxisAngle(SIRVecBase<T,3>(1,0,0),rAngles[0]);
}
template<typename T,typename V> SIRVecBase<T,3> rotate(const SIRQuatBase<T>& q,const V& rValue) noexcept
{
 const SIRVecBase<T,3> v=vectorCast<SIRVecBase<T,3>>(rValue);
 const SIRQuatBase<T> result=q*SIRQuatBase<T>(v[0],v[1],v[2],0)*conjugate(q);
 return SIRVecBase<T,3>(result.x,result.y,result.z);
}
template<typename T,typename V> SIRVecBase<T,3> inverseRotate(const SIRQuatBase<T>& q,const V& rValue) noexcept { return rotate(conjugate(q),rValue); }
template<typename T> SIRQuatBase<T> quaternionExp(const SIRQuatBase<T>& q) noexcept
{
 const T fNorm=std::hypot(std::hypot(q.x,q.y),q.z), fExp=std::exp(q.w);
 const T fScale=fNorm==0?fExp:fExp*std::sin(fNorm)/fNorm;
 return {q.x*fScale,q.y*fScale,q.z*fScale,fExp*std::cos(fNorm)};
}
template<typename T> SIRQuatBase<T> quaternionLog(const SIRQuatBase<T>& q) noexcept
{
 const T fNorm=std::hypot(std::hypot(q.x,q.y),q.z), fReal=std::log(std::hypot(fNorm,q.w));
 if (fNorm==0) { return {q.w<0?std::acos(T(-1)):T(0),0,0,fReal}; }
 const T fScale=std::atan2(fNorm,q.w)/fNorm;
 return {q.x*fScale,q.y*fScale,q.z*fScale,fReal};
}
template<typename T> SIRQuatBase<T> nlerp(const SIRQuatBase<T>& a,const SIRQuatBase<T>& b,T t) noexcept
{
 return ::normalize(a+((::dot(a,b)<0?-b:b)-a)*t);
}
template<typename T> SIRQuatBase<T> slerp(const SIRQuatBase<T>& a,const SIRQuatBase<T>& b,T t) noexcept
{
 const T fDot=::dot(a,b);
 const SIRQuatBase<T> end=fDot<0?-b:b;
 const T fCos=std::fmin(T(1),std::fabs(fDot));
 if (fCos>T(0.9995)) { return nlerp(a,end,t); }
 const T fAngle=std::acos(fCos);
 return (a*std::sin((T(1)-t)*fAngle)+end*std::sin(t*fAngle))/std::sin(fAngle);
}
template<typename T> SIRQuatBase<T> squad(const SIRQuatBase<T>& a,const SIRQuatBase<T>& b,const SIRQuatBase<T>& u,const SIRQuatBase<T>& v,T t) noexcept
{
 return slerp(slerp(a,b,t),slerp(u,v,t),T(2)*t*(T(1)-t));
}
// Rigid transforms: rotation is a unit quaternion, dual part is 0.5*t*r.
template<typename T> struct SIRDualQuatBase
{
 SIRQuatBase<T> real;
 SIRQuatBase<T> dual{T(0)};
 constexpr SIRDualQuatBase operator*(const SIRDualQuatBase& rB) const noexcept { return {real*rB.real,real*rB.dual+dual*rB.real}; }
};
using SIRDualQuaternion=SIRDualQuatBase<float>;
using SIRDualQuaterniond=SIRDualQuatBase<double>;
template<typename T,typename V> bool tryMakeDualQuaternion(const SIRQuatBase<T>& q,const V& rTranslation,SIRDualQuatBase<T>& rOut) noexcept
{
 SIRQuatBase<T> rotation;
 if (!tryNormalize(q,rotation)) { return false; }
 const SIRVecBase<T,3> t=vectorCast<SIRVecBase<T,3>>(rTranslation);
 for (uint32_t i=0;i<3;++i) { if (!std::isfinite(t[i])) { return false; } }
 const SIRDualQuatBase<T> result{rotation,SIRQuatBase<T>(t[0],t[1],t[2],0)*rotation*T(0.5)};
 for (uint32_t i=0;i<4;++i) { if (!std::isfinite(result.dual[i])) { return false; } }
 rOut=result; return true;
}
template<typename T> bool tryNormalize(const SIRDualQuatBase<T>& q,SIRDualQuatBase<T>& rOut) noexcept
{
 const T fNorm=std::hypot(std::hypot(q.real.x,q.real.y),std::hypot(q.real.z,q.real.w));
 if (!(fNorm>0) || !std::isfinite(fNorm)) { return false; }
 const SIRQuatBase<T> real=q.real/fNorm, dual=q.dual/fNorm;
 const SIRQuatBase<T> projected=dual-real*::dot(real,dual);
 for (uint32_t i=0;i<4;++i) { if (!std::isfinite(projected[i])) { return false; } }
 rOut={real,projected}; return true;
}
template<typename T> SIRVecBase<T,3> translation(const SIRDualQuatBase<T>& q) noexcept
{
 const SIRQuatBase<T> t=q.dual*conjugate(q.real)*T(2);
 return SIRVecBase<T,3>(t.x,t.y,t.z);
}
template<typename T,typename V> SIRVecBase<T,3> transformPoint(const SIRDualQuatBase<T>& q,const V& rValue) noexcept { return rotate(q.real,rValue)+translation(q); }
template<typename T> bool blendDualQuaternions(const SIRDualQuatBase<T>* pValues,const T* pWeights,size_t nCount,SIRDualQuatBase<T>& rOut) noexcept
{
 if (!pValues || !pWeights || nCount==0) { return false; }
 size_t iReference=0;
 while (iReference<nCount && pWeights[iReference]==0) { ++iReference; }
 if (iReference==nCount) { return false; }
 SIRDualQuatBase<T> sum{SIRQuatBase<T>(T(0)),SIRQuatBase<T>(T(0))};
 for (size_t i=0;i<nCount;++i) {
  if (!std::isfinite(pWeights[i]) || pWeights[i]<0) { return false; }
  const T fWeight=::dot(pValues[iReference].real,pValues[i].real)<0?-pWeights[i]:pWeights[i];
  sum.real=sum.real+pValues[i].real*fWeight; sum.dual=sum.dual+pValues[i].dual*fWeight;
 }
 return tryNormalize(sum,rOut);
}
#endif
