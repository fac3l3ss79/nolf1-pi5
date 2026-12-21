// ----------------------------------------------------------------------- //
//
// MODULE  : SmokeFX.cpp
//
// PURPOSE : Smoke special FX - Implementation
//
// CREATED : 3/2/98
//
// ----------------------------------------------------------------------- //

#include "Stdafx.h"
#include "SmokeFX.h"
#include "iltclient.h"
#include "ClientUtilities.h"
#include "ClientServerShared.h"

#if defined(__linux__)
#include "SmokeEmission.h"
#include <cstdlib>
#include <cstdio>
#include <strings.h>

static float SmokeSetting(const char* name, float fallback, float lo, float hi)
{
    const char* value = getenv(name);
    if (!value) return fallback;
    char* end = 0;
    float f = strtof(value, &end);
    return end != value && !*end && std::isfinite(f) && f >= lo && f <= hi ? f : fallback;
}
#endif

extern LTVector g_vWorldWindVel;

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CSmokeFX::Init
//
//	PURPOSE:	Init the smoke trail
//
// ----------------------------------------------------------------------- //

LTBOOL CSmokeFX::Init(SFXCREATESTRUCT* psfxCreateStruct)
{
    if (!CBaseParticleSystemFX::Init(psfxCreateStruct)) return LTFALSE;

	m_pTextureName	= "SFX\\Particle\\Smoke1.dtx";

	SMCREATESTRUCT* pSM = (SMCREATESTRUCT*)psfxCreateStruct;

	m_dwFlags = pSM->dwSystemFlags;

	m_vPos					= pSM->vPos;
	m_vColor1				= pSM->vColor1;
	m_vColor2				= pSM->vColor1;
	m_vMinDriftVel			= pSM->vMinDriftVel;
	m_vMaxDriftVel			= pSM->vMaxDriftVel;
	m_fVolumeRadius			= pSM->fVolumeRadius;
	m_fLifeTime				= pSM->fLifeTime;
	m_fRadius				= pSM->fRadius;
	m_fParticleCreateDelta	= pSM->fParticleCreateDelta;
	m_fMinParticleLife		= pSM->fMinParticleLife;
	m_fMaxParticleLife		= pSM->fMaxParticleLife;
	m_nNumParticles			= pSM->nNumParticles;
	m_bIgnoreWind			= pSM->bIgnoreWind;
	m_hstrTexture			= pSM->hstrTexture;

	m_fGravity		= 0.0f;

    return LTTRUE;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CSmokeFX::CreateObject
//
//	PURPOSE:	Create object associated the particle system.
//
// ----------------------------------------------------------------------- //

LTBOOL CSmokeFX::CreateObject(ILTClient *pClientDE)
{
    if (!pClientDE ) return LTFALSE;

	if (m_hstrTexture)
	{
		m_pTextureName = pClientDE->GetStringData(m_hstrTexture);
	}

#if defined(__linux__)
    // Continuous gray chimney smoke only: do not retune snow, shower steam,
    // impact smoke, other textures or transient explosions.
    m_bSmoothGraySmoke = m_pTextureName &&
        !strcasecmp(m_pTextureName, "SFX\\Smoke\\SprTex\\Smoke_Gray2.dtx") &&
        m_fLifeTime >= 100000.0f && m_fParticleCreateDelta > 0.0f &&
        !getenv("LT_LEGACY_HARBOR_SMOKE");
    m_bEmissionPaused = false;
    if (m_bSmoothGraySmoke)
    {
        const float density = SmokeSetting("LT_HARBOR_SMOKE_DENSITY", 3.0f, 1.0f, 4.0f);
        const float scale = SmokeSetting("LT_HARBOR_SMOKE_SCALE", 1.25f, 0.5f, 2.0f);
        uint32 width = 0, height = 0;
        pClientDE->GetSurfaceDims(pClientDE->GetScreenSurface(), &width, &height);
        // BaseParticleSystemFX divides the radius by screen width. Keep this
        // world-space emitter independent of the selected UI resolution;
        // 640 is the original default. Scale is a local visual adjustment.
        if (width > 0) m_fRadius *= (float(width) / 640.0f) * scale;
        m_fParticleCreateDelta /= density;
        // More overlapping puffs, rather than a proportionally darker plume.
        if (m_basecs.bAdjustParticleAlpha)
        {
            float& a = m_basecs.fStartParticleAlpha;
            float& b = m_basecs.fEndParticleAlpha;
            a = 1.0f - powf(1.0f - fminf(1.0f, fmaxf(0.0f, a)), 1.0f / density);
            b = 1.0f - powf(1.0f - fminf(1.0f, fmaxf(0.0f, b)), 1.0f / density);
        }
        if (getenv("LT_SMOKETRACE"))
            printf("[SMOKE] %s: density %.2f scale %.2f interval %.4f, radius %.3f (UI %u), alpha %.3f..%.3f\n",
                   m_pTextureName, density, scale, m_fParticleCreateDelta,
                   width ? m_fRadius / width : m_fRadius, width,
                   m_basecs.fStartParticleAlpha, m_basecs.fEndParticleAlpha);
    }
#endif
    LTBOOL bRet = CBaseParticleSystemFX::CreateObject(pClientDE);

	return bRet;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CSmokeFX::Update
//
//	PURPOSE:	Update the smoke
//
// ----------------------------------------------------------------------- //

LTBOOL CSmokeFX::Update()
{
    if (!m_hObject || !m_pClientDE) return LTFALSE;

    LTFLOAT fTime = m_pClientDE->GetTime();

	if (m_fStartTime < 0)
	{
		m_fStartTime = fTime;

		// Make sure we create the first set of particles on this update.

		m_fLastTime = fTime - m_fParticleCreateDelta;
	}


	// Hide/show the particle system if necessary...

	if (m_hServerObject)
	{
        uint32 dwUserFlags;
		m_pClientDE->GetObjectUserFlags(m_hServerObject, &dwUserFlags);

        uint32 dwFlags = m_pClientDE->GetObjectFlags(m_hObject);

		if (!(dwUserFlags & USRFLG_VISIBLE))
		{
#if defined(__linux__)
            m_bEmissionPaused = true;
#endif
			// Once last puff as disappeared, hide the system (no new puffs
			// will be added...)

			if (dwFlags & FLAG_VISIBLE)
			{
				if (fTime > m_fLastTime + m_fMaxParticleLife)
				{
					m_pClientDE->SetObjectFlags(m_hObject, dwFlags & ~FLAG_VISIBLE);
				}
			}
			else
			{
				m_fLastTime = fTime;
			}

            return LTTRUE;
		}
		else
		{
			m_pClientDE->SetObjectFlags(m_hObject, dwFlags | FLAG_VISIBLE);
		}
	}



	// Check to see if we should just wait for last smoke puff to go away...

	if (fTime > m_fStartTime + m_fLifeTime)
	{
		if (fTime > m_fLastTime + m_fMaxParticleLife)
		{
            return LTFALSE;
		}

        return LTTRUE;
	}


	// See if it is time to add some more smoke...
    int nBursts = 0;
    bool bTimed = false;
#if defined(__linux__)
    bTimed = m_bSmoothGraySmoke && !getenv("LT_LEGACY_SMOKE_TIMING");
    if (bTimed)
    {
        if (m_bEmissionPaused) m_fLastTime = fTime - m_fParticleCreateDelta;
        nBursts = NolfSmokeBursts(fTime, m_fParticleCreateDelta, m_fLastTime);
    }
    m_bEmissionPaused = false;
#endif
    if (!bTimed && fTime >= m_fLastTime + m_fParticleCreateDelta)
    {
        nBursts = 1;
        m_fLastTime = fTime;
    }
    for (int burst = 0; burst < nBursts; ++burst)
	{
        // Spread catch-up puffs along their drift paths instead of spawning
        // all of them at the same spot. The SDK exposes only initial
        // lifetime, so shorten it by the missed time.
        float age = bTimed ? fTime - m_fLastTime +
                       (nBursts - 1 - burst) * m_fParticleCreateDelta : 0.0f;
        if (age < 0.0f) age = 0.0f;
        if (age > 0.25f) age = 0.25f;
        LTVector vDriftVel, vColor, vPos;

		// What is the range of colors?

        LTFLOAT fRange = m_vColor2.x - m_vColor1.x;


		// Determine how many particles to add...

		int nNumParticles = GetNumParticles(m_nNumParticles);

		// Build the individual smoke puffs...

		for (int j=0; j < nNumParticles; j++)
		{
			VEC_SET(vPos,  GetRandom(-m_fVolumeRadius, m_fVolumeRadius),
					-2.0f, GetRandom(-m_fVolumeRadius, m_fVolumeRadius));

			VEC_SET(vDriftVel,
					GetRandom(m_vMinDriftVel.x, m_vMaxDriftVel.x),
					GetRandom(m_vMinDriftVel.y, m_vMaxDriftVel.y),
					GetRandom(m_vMinDriftVel.z, m_vMaxDriftVel.z));

			if (!m_bIgnoreWind)
			{
				VEC_ADD(vDriftVel, vDriftVel, g_vWorldWindVel);
			}

			GetRandomColorInRange(vColor);

            LTFLOAT fLifeTime = GetRandom(m_fMinParticleLife, m_fMaxParticleLife);

			vDriftVel -= (m_vVel * 0.1f);

            if (bTimed)
            {
                if (fLifeTime <= age) continue;
                vPos += vDriftVel * age;
                fLifeTime -= age;
            }
			m_pClientDE->AddParticle(m_hObject, &vPos, &vDriftVel, &vColor, fLifeTime);
		}
	}


	return CBaseParticleSystemFX::Update();
}