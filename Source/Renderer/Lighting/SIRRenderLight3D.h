/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_RENDER_LIGHT_3D_H__
#define __SIR_RENDER_LIGHT_3D_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderLight.h"
#include <Core/Math/Vectors/SIRVec3.h>

enum class SIRLightBakeMode : uint8_t
{
	Disabled,
	Static,
	Dynamic
};

class SIRRenderLight3D : public SIRRenderLight
{
public:
protected:
	SIRLightBakeMode m_eMode;

	float m_fDistanceFadeBegin;
	float m_fDistanceFadeLength;
	float m_fDistanceFadeShadow;
	bool m_bDistanceFadeEnabled;

	float m_fLightAngularDistance;

	float m_fLightEnergy;
	float m_fLightIndirectEnergy;
	float m_fLightIntensityLumens;
	float m_fLightIntensityLux;
	bool m_bLightNegative;

	float m_fLightSize;
	float m_fLightSpecular;
	float m_fLightTemperature;
	float m_fLightVolumetricFogEnergy;

	uint32_t m_eLightCullMask;

	float m_fShadowBias;
	float m_fShadowBlur;
	float m_fShadowNormalBias;
	float m_fShadowOpacity;
	uint32_t m_eShadowCasterMask;
	bool m_bShadowEnabled;
	bool m_bReverseCullFace;
};

#endif // __SIR_RENDER_LIGHT_3D_H__
