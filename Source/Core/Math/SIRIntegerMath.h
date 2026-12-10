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

#ifndef __SIR_INTEGER_MATH_H__
#define __SIR_INTEGER_MATH_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <limits>
#include <cmath>
#include <type_traits>
#include <stdint.h>

// Interpret low bits as two's complement without out-of-range signed casts.
template<typename T> constexpr T integerFromBits(uint64_t nBits) noexcept
{
 static_assert(std::is_integral<T>::value && sizeof(T)<=8,"integer lane required");
 if constexpr (std::is_same<T,bool>::value) { return nBits!=0; }
 else {
  using U=std::make_unsigned_t<T>;
  const U nValue=U(nBits);
  if constexpr (std::is_signed<T>::value) {
   if (nValue>U(std::numeric_limits<T>::max())) { return T(-1-T(U(~nValue))); }
  }
  return T(nValue);
 }
}
template<typename T> constexpr T wrappingAdd(T a,T b) noexcept
{
 if constexpr (std::is_integral<T>::value) { return integerFromBits<T>(uint64_t(a)+uint64_t(b)); }
 else { return T(a+b); }
}
template<typename T> constexpr T wrappingSubtract(T a,T b) noexcept
{
 if constexpr (std::is_integral<T>::value) { return integerFromBits<T>(uint64_t(a)-uint64_t(b)); }
 else { return T(a-b); }
}
template<typename T> constexpr T wrappingMultiply(T a,T b) noexcept
{
 if constexpr (std::is_integral<T>::value) { return integerFromBits<T>(uint64_t(a)*uint64_t(b)); }
 else { return T(a*b); }
}
template<typename T> constexpr bool tryDivide(T a,T b,T& rOut) noexcept
{
 if (b==T(0)) { return false; }
 if constexpr (std::is_integral<T>::value && std::is_signed<T>::value) {
  if (a==std::numeric_limits<T>::lowest() && b==T(-1)) { return false; }
 }
 const T result=T(a/b);
 if constexpr (std::is_floating_point<T>::value) { if (!std::isfinite(result)) { return false; } }
 rOut=result; return true;
}
// Vector integer operator policy: zero divisor -> zero; min/-1 wraps.
// Checked callers use tryDivide instead. Floating arithmetic remains IEEE.
template<typename T> constexpr T wrappingDivide(T a,T b) noexcept
{
 if constexpr (std::is_integral<T>::value) {
  if (b==T(0)) { return T(0); }
  if constexpr (std::is_signed<T>::value) { if (a==std::numeric_limits<T>::lowest() && b==T(-1)) { return a; } }
 }
 return T(a/b);
}
template<typename T> constexpr T wrappingRemainder(T a,T b) noexcept
{
 static_assert(std::is_integral<T>::value,"integer lane required");
 if (b==T(0)) { return T(0); }
 if constexpr (std::is_signed<T>::value) { if (a==std::numeric_limits<T>::lowest() && b==T(-1)) { return T(0); } }
 return T(a%b);
}
template<typename T> constexpr T wrappingShiftLeft(T a,T b) noexcept
{
 constexpr uint32_t WIDTH=std::is_same<T,bool>::value?1:sizeof(T)*8;
 if (uint64_t(b)>=WIDTH) { return T(0); }
 return integerFromBits<T>(uint64_t(a)<<uint32_t(b));
}
template<typename T> constexpr T wrappingShiftRight(T a,T b) noexcept
{
 constexpr uint32_t WIDTH=std::is_same<T,bool>::value?1:sizeof(T)*8;
 if (uint64_t(b)>=WIDTH) { return std::is_signed<T>::value && a<T(0)?T(-1):T(0); }
 if constexpr (std::is_signed<T>::value) {
  if (a<0) { return T(-1-T(uint64_t(-1-a)>>uint32_t(b))); }
 }
 return T(uint64_t(a)>>uint32_t(b));
}
template<typename T> constexpr bool tryAdd(T a,T b,T& rOut) noexcept
{
 static_assert(std::is_integral<T>::value && !std::is_same<T,bool>::value,"nonboolean integer required");
 if constexpr (std::is_signed<T>::value) {
  if (b>0 && a>std::numeric_limits<T>::max()-b) { return false; }
  if (b<0 && a<std::numeric_limits<T>::lowest()-b) { return false; }
 } else if (a>std::numeric_limits<T>::max()-b) { return false; }
 rOut=T(a+b); return true;
}
template<typename T> constexpr bool trySubtract(T a,T b,T& rOut) noexcept
{
 static_assert(std::is_integral<T>::value && !std::is_same<T,bool>::value,"nonboolean integer required");
 if constexpr (std::is_signed<T>::value) {
  if (b>0 && a<std::numeric_limits<T>::lowest()+b) { return false; }
  if (b<0 && a>std::numeric_limits<T>::max()+b) { return false; }
 } else if (a<b) { return false; }
 rOut=T(a-b); return true;
}
template<typename T> constexpr bool tryMultiply(T a,T b,T& rOut) noexcept
{
 static_assert(std::is_integral<T>::value && !std::is_same<T,bool>::value,"nonboolean integer required");
 if (a==0 || b==0) { rOut=0; return true; }
 if constexpr (std::is_signed<T>::value) {
  if (a>0) {
   if (b>0 && a>std::numeric_limits<T>::max()/b) { return false; }
   if (b<0 && b<std::numeric_limits<T>::lowest()/a) { return false; }
  } else {
   if (b>0 && a<std::numeric_limits<T>::lowest()/b) { return false; }
   if (b<0 && a<std::numeric_limits<T>::max()/b) { return false; }
  }
 } else if (a>std::numeric_limits<T>::max()/b) { return false; }
 rOut=wrappingMultiply(a,b); return true;
}
template<typename T> constexpr T saturatingAdd(T a,T b) noexcept { T result{}; return tryAdd(a,b,result)?result:b<T(0)?std::numeric_limits<T>::lowest():std::numeric_limits<T>::max(); }
template<typename T> constexpr T saturatingSubtract(T a,T b) noexcept { T result{}; return trySubtract(a,b,result)?result:b<T(0)?std::numeric_limits<T>::max():std::numeric_limits<T>::lowest(); }
template<typename T> constexpr T saturatingMultiply(T a,T b) noexcept { T result{}; return tryMultiply(a,b,result)?result:(a<T(0))!=(b<T(0))?std::numeric_limits<T>::lowest():std::numeric_limits<T>::max(); }
#endif
