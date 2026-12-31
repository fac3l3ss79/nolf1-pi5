 // ----------------------------------------------------------------------- //
//
// MODULE  : FlashLight.cpp
//
// PURPOSE : FlashLight class - Implementation
//
// CREATED : 07/21/99
//
// (c) 1999 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //

#include "Stdafx.h"
#include "FlashLight.h"
#include "GameClientShell.h"
#include "ClientUtilities.h"
#include "VarTrack.h"
#include "BaseScaleFX.h"
#include "MsgIDs.h"
#if defined(__linux__)
#include "ltplayerflash.h"
#endif
#include "VehicleMgr.h"
#if defined(__linux__)
#include "ltflashfootprint.h"
#include "ltbeamfidelity.h"
#include "ltbeamshaft.h"
#include <cstdlib>
#include <cstring>

static bool AlignedGuardFlashlight()
{
    static const bool enabled = []() {
        const char* e = getenv("LT_FLASH_ALIGN");
        return !getenv("LT_FLASH_LEGACY") && !(e && strcmp(e, "0") == 0);
    }();
    return enabled;
}

static float GuardFlashlightSpread()
{
    static const float spread = []() {
        const char* e = getenv("LT_FLASH_SPREAD");
        if (!e || !*e) return 2.5f;
        char* end = 0;
        const float value = strtof(e, &end);
        if (end == e || *end != '\0' || !std::isfinite(value)) return 2.5f;
        return value < 1.0f ? 1.0f : (value > 4.0f ? 4.0f : value);
    }();
    return spread;
}
#endif

extern CGameClientShell* g_pGameClientShell;

VarTrack	g_cvarFLMinLightRadius;
VarTrack	g_cvarFLMaxLightRadius;
VarTrack	g_cvarFLMaxLightDist;
VarTrack	g_cvarFLBeamMinRadius;
VarTrack	g_cvarFLBeamRadius;
VarTrack	g_cvarFLBeamAlpha;
VarTrack	g_cvarFLBeamUOffset;
VarTrack	g_cvarFLBeamROffset;
VarTrack	g_cvarFLPolyBeam;
VarTrack	g_cvarFLNumSegments;
VarTrack	g_cvarFLMinBeamLen;
VarTrack	g_cvarFLServerUpdateTime;

static LTBOOL NonSolidFilterFn(HOBJECT hTest, void *pUserData)
{
    // Exclusions are a rejection, not permission to hit the player.
    // The old branch returned TRUE when ObjListFilterFn returned FALSE.
    if (!ObjListFilterFn(hTest, pUserData)) return LTFALSE;
    return (g_pLTClient->GetObjectFlags(hTest) & FLAG_SOLID) != 0;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLight::CFlashLight()
//
//	PURPOSE:	Constructor
//
// ----------------------------------------------------------------------- //

CFlashLight::CFlashLight()
{
    m_bOn               = LTFALSE;

    m_hLight            = LTNULL;

	m_fMinLightRadius	= 75.0f;
	m_fMaxLightRadius	= 500.0f;
	m_fMaxLightDist		= 10000.0f;

    m_fServerUpdateTimer = (LTFLOAT)INT_MAX;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLight::~CFlashLight()
//
//	PURPOSE:	Destructor
//
// ----------------------------------------------------------------------- //

CFlashLight::~CFlashLight()
{
	if (m_hLight)
	{
        g_pLTClient->DeleteObject(m_hLight);
        m_hLight = LTNULL;
	}
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLight::TurnOn()
//
//	PURPOSE:	Turn light on
//
// ----------------------------------------------------------------------- //

void CFlashLight::TurnOn()
{
	CreateLight();

	if (m_hLight)
	{
        m_bOn = LTTRUE;
        uint32 dwFlags = g_pLTClient->GetObjectFlags(m_hLight);
        g_pLTClient->SetObjectFlags(m_hLight, dwFlags | FLAG_VISIBLE);

		dwFlags = m_LightBeam.GetFlags();
		m_LightBeam.SetFlags(dwFlags | FLAG_VISIBLE);

		if ( UpdateServer() )
		{
			HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
			g_pLTClient->WriteToMessageByte(hMessage, CP_FLASHLIGHT);
			g_pLTClient->WriteToMessageByte(hMessage, FL_ON);
			g_pLTClient->EndMessage(hMessage);
		}
	}
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLight::TurnOff()
//
//	PURPOSE:	Turn light off
//
// ----------------------------------------------------------------------- //

void CFlashLight::TurnOff()
{
	if (m_hLight)
	{
        m_bOn = LTFALSE;
        uint32 dwFlags = g_pLTClient->GetObjectFlags(m_hLight);
        g_pLTClient->SetObjectFlags(m_hLight, dwFlags & ~FLAG_VISIBLE);

		dwFlags = m_LightBeam.GetFlags();
		m_LightBeam.SetFlags(dwFlags & ~FLAG_VISIBLE);

		if ( UpdateServer() )
		{
			HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
			g_pLTClient->WriteToMessageByte(hMessage, CP_FLASHLIGHT);
			g_pLTClient->WriteToMessageByte(hMessage, FL_OFF);
			g_pLTClient->EndMessage(hMessage);
		}
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLight::CreateLight()
//
//	PURPOSE:	Create the dynamic light
//
// ----------------------------------------------------------------------- //

void CFlashLight::CreateLight()
{
	if (m_hLight) return;

    g_cvarFLMinLightRadius.Init(g_pLTClient, "FLMinRadius", NULL, m_fMinLightRadius);
    g_cvarFLMaxLightRadius.Init(g_pLTClient, "FLMaxRadius", NULL, m_fMaxLightRadius);
    g_cvarFLMaxLightDist.Init(g_pLTClient, "FLMaxDist", NULL, m_fMaxLightDist);
    g_cvarFLBeamMinRadius.Init(g_pLTClient, "FLBeamMinRadius", NULL, 10.0f);
    g_cvarFLBeamRadius.Init(g_pLTClient, "FLBeamRadius", NULL, 150.0f);
    g_cvarFLBeamAlpha.Init(g_pLTClient, "FLBeamAlpha", NULL, 0.2f);
    g_cvarFLBeamUOffset.Init(g_pLTClient, "FLBeamUOffset", NULL, -10.0f);
    g_cvarFLBeamROffset.Init(g_pLTClient, "FLBeamROffset", NULL, 0.0f);
    g_cvarFLNumSegments.Init(g_pLTClient, "FLNumSegments", NULL, 1.0f);
    g_cvarFLPolyBeam.Init(g_pLTClient, "FLPolyBeam", NULL, 1.0f);
    g_cvarFLMinBeamLen.Init(g_pLTClient, "FLMinBeamLen", NULL, 0.0f);
    g_cvarFLServerUpdateTime.Init(g_pLTClient, "FLServerUpdateTime", LTNULL, 0.20f);


	HOBJECT hCamera = g_pGameClientShell->GetCamera();
	if (!hCamera) return;

	ObjectCreateStruct createStruct;
	INIT_OBJECTCREATESTRUCT(createStruct);

	createStruct.m_ObjectType = OT_LIGHT;
	createStruct.m_Flags = FLAG_VISIBLE;
    g_pLTClient->GetObjectPos(hCamera, &(createStruct.m_Pos));

    m_hLight = g_pLTClient->CreateObject(&createStruct);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLight::Update()
//
//	PURPOSE:	Update the flash light
//
// ----------------------------------------------------------------------- //

void CFlashLight::Update()
{
	if (!m_bOn || !m_hLight) return;

	// Calculate light position...

    HLOCALOBJ hPlayerObj = g_pLTClient->GetClientObject();
	if (!hPlayerObj) return;

    // Exclude the emitter too, and do not terminate the filter early if
    // the local movement proxy is absent during a cinematic.
    HOBJECT hFilterList[4];
    unsigned nFilter = 0;
    hFilterList[nFilter++] = hPlayerObj;
    HOBJECT hMover = g_pGameClientShell->GetMoveMgr()->GetObject();
    if (hMover) hFilterList[nFilter++] = hMover;
    HOBJECT hEmitter = GetEmitterObject();
    if (hEmitter) hFilterList[nFilter++] = hEmitter;
    hFilterList[nFilter] = LTNULL;

	IntersectQuery qInfo;
	IntersectInfo iInfo;

    LTRotation rRot;
	LTVector vPos, vEndPos, vUOffset, vROffset;

	// A socket may briefly be unavailable during a cinematic transition.
    vPos.Init(); vEndPos.Init(); vUOffset.Init(); vROffset.Init();
    GetLightPositions(vPos, vEndPos, vUOffset, vROffset);
    if ((vEndPos-vPos).MagSqr() < 0.0001f)
    {
        g_pLTClient->SetLightRadius(m_hLight, 0.0f);
        m_LightBeam.SetFlags(m_LightBeam.GetFlags() & ~FLAG_VISIBLE);
        return;
    }

	qInfo.m_From = vPos;
	qInfo.m_To   = vEndPos;

	qInfo.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID;
	qInfo.m_FilterFn = NonSolidFilterFn;
	qInfo.m_pUserData = hFilterList;

    const LTBOOL bHit = g_pLTClient->IntersectSegment(&qInfo, &iInfo);
    if (bHit) vEndPos = iInfo.m_Point;

#if defined(__linux__)
    // Shared flashlight rendering for the on-foot player and remote AI.
    // Vehicles and third-person player retain their previous behavior.
    const bool bPlayerBeam = !hEmitter && g_pGameClientShell->IsFirstPerson() &&
        !g_pGameClientShell->GetMoveMgr()->GetVehicleMgr()->IsVehiclePhysics() &&
        !getenv("LT_FLASH_LEGACY") && !getenv("LT_PLAYERFLASH_LEGACY");
    const bool bGuardBeam = hEmitter && !getenv("LT_FLASH_LEGACY") &&
                            !getenv("LT_NPCFLASH_LEGACY");
    const bool bSharedBeam = bPlayerBeam || bGuardBeam;
    // The local view needs a natural perspective profile, not the
    // external-camera taper used for a remote flashlight.
    const bool bPlayerProfile = bPlayerBeam && !getenv("LT_PLAYERFLASH_PROFILE_LEGACY");
    LTScene_SetPlayerFlashSoftFalloff((void*)m_hLight,
        bPlayerProfile && !getenv("LT_PLAYERFLASH_SPOT_LEGACY"));
#endif

    m_fServerUpdateTimer += g_pGameClientShell->GetFrameTime();
	if (m_fServerUpdateTimer > g_cvarFLServerUpdateTime.GetFloat())
	{
		m_fServerUpdateTimer = 0.0f;

		if ( UpdateServer() )
		{
			HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
			g_pLTClient->WriteToMessageByte(hMessage, CP_FLASHLIGHT);
			g_pLTClient->WriteToMessageByte(hMessage, FL_UPDATE);
			g_pLTClient->WriteToMessageCompVector(hMessage, &vEndPos);
			g_pLTClient->EndMessage(hMessage);
		}
	}

    // Keep the dynamic light just in front of the ray-hit surface, not
    // centred on/in the wall. The visible beam still ends at the actual hit.
    LTVector vLightPos = vEndPos;
#if defined(__linux__)
    const bool bLegacyFlash = getenv("LT_FLASH_LEGACY") != 0;
    const bool bAlignedGuard = AlignedGuardFlashlight() && hEmitter != LTNULL;
    LTFLOAT fSetback = 0.0f;
    if (bHit && !bLegacyFlash)
    {
        LTVector vBack = vPos-vEndPos;
        LTFLOAT fBack = vBack.Mag();
        if (fBack > 0.01f)
        {
            fSetback = fBack < 4.0f ? fBack*0.5f : 2.0f;
            vLightPos += vBack * (fSetback/fBack);
        }
    }
#endif
    g_pLTClient->SetObjectPos(m_hLight, &vLightPos);

    LTVector vDir = vEndPos - vPos;
    LTFLOAT fDist = vDir.Mag();
    if (fDist > 0.001f) vDir /= fDist;
    else vDir.Init();

    LTFLOAT fLightRadius = g_cvarFLMinLightRadius.GetFloat() +
		((g_cvarFLMaxLightRadius.GetFloat() - g_cvarFLMinLightRadius.GetFloat()) * fDist / g_cvarFLMaxLightDist.GetFloat());
#if defined(__linux__)
    const float authoredRadius = fLightRadius;
    if (bSharedBeam)
    {
        static const float playerSpread = LTPlayerFlashSpread(getenv("LT_PLAYERFLASH_SPREAD"));
        static const float npcSpread = LTPlayerFlashSpread(getenv("LT_NPCFLASH_SPREAD"));
        // Maintain angular coverage. Don't put a point light in empty air.
        fLightRadius = bHit ? LTPlayerFlashRadius(fDist, fLightRadius,
                            g_cvarFLMaxLightRadius.GetFloat(),
                            bPlayerBeam ? playerSpread : npcSpread) : 0.0f;
        if (bPlayerProfile)
        {
            static const float spotSpread = LTFlashProfileValue(
                getenv("LT_PLAYERFLASH_SPOT_SPREAD"), 0.28f, 0.04f, 0.60f);
            fLightRadius = bHit ? LTFlashProfileSpotRadius(fDist,
                g_cvarFLMinLightRadius.GetFloat(), g_cvarFLMaxLightRadius.GetFloat(),
                spotSpread) : 0.0f;
            if (LTBeamFidelity::Enabled() && bHit)
                fLightRadius = LTBeamFidelity::PlayerRadius(authoredRadius, fLightRadius,
                    g_cvarFLMaxLightRadius.GetFloat());
        }
    }
#endif

#if defined(__linux__)
    float fAlignedStart = 0.0f, fAlignedEnd = 0.0f;
    const float spread = GuardFlashlightSpread();
    LTFlashFootprint footprint;
    if (bAlignedGuard)
    {
        LTFlashBeamWidths(fDist, g_cvarFLBeamMinRadius.GetFloat(),
                          g_cvarFLBeamRadius.GetFloat(), fAlignedStart, fAlignedEnd);
        // The beam ribbon is only the bright core of the illumination.
        // On a miss at the guard's short 200-unit cast limit, keep the old
        // endpoint light but constrain it to the same forward cone; nearby
        // receivers can still be lit even if the central ray hit nothing.
        // spread=1 gives the exact previous alignment-patch behavior.
        const float litWidth = LTFlashSpreadWidth(fAlignedEnd, spread);
        if (bHit || spread > 1.0f)
        {
            const float rayFrom[3] = {vPos.x, vPos.y, vPos.z};
            const float rayHit[3] = {vEndPos.x, vEndPos.y, vEndPos.z};
            footprint = LTMakeFlashFootprint(rayFrom, rayHit,
                                              fAlignedStart, litWidth, fSetback);
        }
        if (!footprint.active()) fLightRadius = 0.0f;
        else if (spread > 1.0f)
            fLightRadius = LTFlashSpreadBoundingRadius(fLightRadius, litWidth);
        // The aligned NPC footprint also has hard axial clipping planes.
        // Feather its margins without changing the central hit light.
        footprint.softAxial = bGuardBeam && LTBeamFidelity::Enabled() &&
            LTBeamShaft::NPCSoftCapEnabled();
    }
    // Clear stale metadata when the aligned guard path is inactive.
    LTScene_SetFlashlightFootprint((void*)m_hLight, footprint);
#endif
    g_pLTClient->SetLightRadius(m_hLight, fLightRadius);
#if defined(__linux__)
    // This metadata is only for model receivers; the world keeps the same
    // endpoint light/guard footprint. Clear on every non-hit or legacy path.
    const float axis[3] = {vDir.x,vDir.y,vDir.z};
    const auto impact = LTBeamFidelity::MakeImpact(
        LTBeamFidelity::Enabled() && bSharedBeam && bHit && fLightRadius>0.f,axis);
    LTScene_SetBeamImpact((void*)m_hLight,impact);
    // Optional older guard-spread code can create a radius on a miss.
    // Do not let that compatibility path reintroduce a floating light.
    if (bGuardBeam && !bHit && fLightRadius > 0.0f)
    {
        fLightRadius = 0.0f;
        g_pLTClient->SetLightRadius(m_hLight, 0.0f);
    }
#endif

    LTVector vColor = LTVector(GetRandom(235.0f, 255.0f), GetRandom(235.0f, 255.0f), GetRandom(200.0f, 235.0f));;
    LTVector vLightColor = vColor / 255.0f;
#if defined(__linux__)
    if (bPlayerProfile)
    {
        // Only alter this light's intensity and tint, not world gamma or
        // dynamic lighting for guards, muzzle flashes or scripted effects.
        static const float gain = LTFlashProfileValue(
            getenv("LT_PLAYERFLASH_SPOT_GAIN"), 0.46f, 0.0f, 1.5f);
        vLightColor *= gain;
        vLightColor.z *= 0.96f;
    }
#endif

    g_pLTClient->SetLightColor(m_hLight, vLightColor.x, vLightColor.y, vLightColor.z);

#if defined(__linux__)
    if (getenv("LT_FLASHTRACE"))
    {
        static unsigned nFrame = 0;
        if ((nFrame++ % 60) == 0)
        {
            if (bPlayerBeam)
                printf("[PLAYERFLASH] centered-ribbon=1 hit=%d dist=%.1f radius=%.1f spread=%.2f\n",
                       (int)bHit, fDist, fLightRadius,
                       LTPlayerFlashSpread(getenv("LT_PLAYERFLASH_SPREAD")));
            if (bGuardBeam)
                printf("[NPCFLASH] centered-ribbon=1 hit=%d dist=%.1f radius=%.1f maxRange=%.1f\n",
                       (int)bHit, fDist, fLightRadius,
                       LTNPCFlashRange(getenv("LT_NPCFLASH_RANGE")));
            if (LTBeamFidelity::Enabled())
                printf("[BEAM10-FLASH] hit=%d radius=%.1f authored=%.1f modelImpact=%d\n",
                       int(bHit),fLightRadius,authoredRadius,int(impact.active));
            printf("[FLASH] hit=%d dist=%.1f radius=%.1f origin=(%.1f %.1f %.1f) end=(%.1f %.1f %.1f) beam=%g\n",
                   (int)bHit, fDist, fLightRadius, vPos.x, vPos.y, vPos.z,
                   vEndPos.x, vEndPos.y, vEndPos.z, g_cvarFLPolyBeam.GetFloat());
            if (bAlignedGuard)
                printf("[FLASH-ALIGN] active=%d spread=%.2f beam=%.1f->%.1f litWidth=%.1f light=(%.1f %.1f %.1f) axis=(%.3f %.3f %.3f)\n",
                       (int)footprint.active(), spread, fAlignedStart, fAlignedEnd,
                       2.0f*footprint.endRadius, vLightPos.x, vLightPos.y, vLightPos.z,
                       footprint.axis[0], footprint.axis[1], footprint.axis[2]);
            fflush(stdout);
        }
    }
#endif


	// Show the light beam...

	if (g_cvarFLPolyBeam.GetFloat() > 0 && fDist > 0.001f)
	{
		PLFXCREATESTRUCT pls;

		vPos += vUOffset;
		vPos += vROffset;

		pls.pTexture			= "sfx\\test\\fxtest42.dtx";
		pls.dwTexAddr			= LTTEXADDR_CLAMP;
		pls.vStartPos			= vPos;
		pls.vEndPos				= vEndPos;
		pls.vInnerColorStart	= vColor;
		pls.vInnerColorEnd		= vColor;
        pls.vOuterColorStart    = vColor;
        pls.vOuterColorEnd      = vColor;
		pls.fAlphaStart			= g_cvarFLBeamAlpha.GetFloat();
		pls.fAlphaEnd			= g_cvarFLBeamAlpha.GetFloat();
		pls.fMinWidth			= g_cvarFLBeamMinRadius.GetFloat();
		pls.fMaxWidth			= g_cvarFLBeamRadius.GetFloat();
		pls.fMinDistMult		= 1.0f;
		pls.fMaxDistMult		= 1.0f;
		pls.fLifeTime			= 1.0f;
		pls.fAlphaLifeTime		= 1.0f;
		pls.fPerturb			= 0.0f;
        pls.bAdditive           = LTTRUE; // LTFALSE;
        pls.bNoZ                = LTTRUE;
		pls.bAlignFlat			= LTTRUE;
		pls.nWidthStyle			= PLWS_CONSTANT;
#if defined(__linux__)
        if (!bLegacyFlash)
        {
            // The original constant-width, camera-right ribbon looks like
            // a bar detached from the flashlight when viewed obliquely.
            // Use an expanding camera-facing ribbon with the same texture.
            const LTFLOAT fEndWidth = pls.fMinWidth + 0.42f * fDist;
            if (fEndWidth < pls.fMaxWidth) pls.fMaxWidth = fEndWidth;
            if (pls.fMaxWidth < pls.fMinWidth) pls.fMaxWidth = pls.fMinWidth;
            pls.bAlignFlat = LTFALSE;
            pls.nWidthStyle = PLWS_SMALL_TO_BIG;
            if (bAlignedGuard)
            {
                // Keep the visible shaft narrow; the light footprint may be wider.
                pls.fMinWidth = fAlignedStart;
                pls.fMaxWidth = fAlignedEnd;
            }
        }
#endif
		pls.nNumSegments		= (int)g_cvarFLNumSegments.GetFloat();
#if defined(__linux__)
        if (bSharedBeam)
        {
            // The old single ribbon puts its brightest edge off the ray
            // and its textured cap across the impact pool. Draw a symmetric
            // diffuse ribbon, with its spine running to the actual hit.
            // Start slightly forward of the eye so the perspective near
            // plane does not magnify a wide ribbon over the HUD.
            // NPCs have an actual world-space lens: no camera-near-plane
            // lead is needed, and both cast and ribbon begin at that lens.
            const float lead = !bPlayerBeam ? 0.0f :
                               (fDist*0.25f < 12.0f ? fDist*0.25f : 12.0f);
            vPos += vDir * lead;
            pls.vStartPos = vPos;
            pls.pTexture = LTNULL;
            pls.dwColorOp = LTOP_SELECTDIFFUSE;
            pls.bCenteredRibbon = LTTRUE;
            // All AI flashlights, including scripted cutscenes, use the same
            // continuous gradient as the player without changing their lens,
            // cast endpoint, taper, colour or dynamic light.
            pls.bNPCFlashGradient = bGuardBeam && !getenv("LT_NPCFLASH_GRADIENT_LEGACY")
                ? LTTRUE : LTFALSE;
            if (bGuardBeam && getenv("LT_FLASHTRACE"))
            {
                static bool reportedGradient = false;
                if (!reportedGradient)
                {
                    reportedGradient = true;
                    printf("[NPCFLASH-GRADIENT] analytic=%d\n", (int)pls.bNPCFlashGradient);
                    fflush(stdout);
                }
            }
            pls.bAlignFlat = LTFALSE;
            pls.nWidthStyle = PLWS_SMALL_TO_BIG;
            pls.nNumSegments = 1;
            const float w = pls.fMinWidth + (bPlayerBeam ? 0.08f : 0.20f)*fDist;
            if (w < pls.fMaxWidth) pls.fMaxWidth = w;
            if (pls.fMaxWidth < pls.fMinWidth) pls.fMaxWidth = pls.fMinWidth;
            // Keep the soft shaft proportional to the actual receiving
            // pool, rather than the old narrow FLBeamRadius cap alone.
            static const float fill = LTFlashBeamFill(getenv("LT_FLASH_BEAM_FILL"));
            pls.fMaxWidth = LTFlashBeamEndWidth(pls.fMaxWidth, fLightRadius, fill);
            if (bPlayerProfile)
            {
                static const float shaftSpread = LTFlashProfileValue(
                    getenv("LT_PLAYERFLASH_SHAFT_SPREAD"), 0.22f, 0.04f, 0.45f);
                pls.bPlayerFlashProfile = LTTRUE;
                // Keep physical widening with distance independently of the
                // radius of the endpoint's spherical dynamic light.
                pls.fMaxWidth = LTFlashProfileEndWidth(pls.fMinWidth, fDist,
                    shaftSpread, g_cvarFLBeamRadius.GetFloat());
                if (LTBeamFidelity::Enabled())
                {
                    pls.fMaxWidth = LTBeamFidelity::PlayerEndWidth(pls.fMaxWidth, fLightRadius, fill);
                    if (LTBeamShaft::Enabled() && bHit)
                    {
                        static const float shaftFill = LTFlashProfileValue(
                            getenv("LT_BEAMSHAFT_FILL"), 1.0f, .65f, 1.0f);
                        pls.fMaxWidth = LTBeamShaft::EndWidth(
                            pls.fMaxWidth, pls.fMinWidth, fLightRadius, shaftFill);
                        if (getenv("LT_FLASHTRACE"))
                        {
                            static unsigned frames=0;
                            if ((frames++%120)==0)
                                printf("[BEAM10B-SHAFT] width=%.1f poolDiameter=%.1f fill=%.2f\n",
                                       pls.fMaxWidth,2.f*fLightRadius,shaftFill);
                        }
                    }
                }
                // Subtle warm beam; preserve the authored alpha setting.
                pls.vInnerColorStart.z *= 0.96f;
                pls.vInnerColorEnd.z *= 0.96f;
                pls.vOuterColorStart.z *= 0.96f;
                pls.vOuterColorEnd.z *= 0.96f;
            }
        }
#endif

        LTBOOL bUpdateBeam = LTTRUE;

		if (m_LightBeam.HasBeenDrawn())
		{
			// Keep the light beam in the vis list...

			m_LightBeam.SetPos(vPos);

			// Hide the beam if it is too short...

            uint32 dwFlags = m_LightBeam.GetFlags();

			if (fDist < g_cvarFLMinBeamLen.GetFloat())
			{
				// Fade alpha out as beam gets shorter to help hide
				// the poly line...

				pls.fAlphaStart *= fDist / g_cvarFLMinBeamLen.GetFloat();

				if (pls.fAlphaStart < 0.01f)
				{
					dwFlags &= ~FLAG_VISIBLE;
					bUpdateBeam = LTFALSE;
				}
			}
			else
			{
				dwFlags |= FLAG_VISIBLE;
			}

			m_LightBeam.SetFlags(dwFlags);
			m_LightBeam.ReInit(&pls);
		}
		else
		{
			m_LightBeam.Init(&pls);
            m_LightBeam.CreateObject(g_pLTClient);
		}

		if (bUpdateBeam)
		{
			m_LightBeam.Update();
		}
	}
    else
        m_LightBeam.SetFlags(m_LightBeam.GetFlags() & ~FLAG_VISIBLE);
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLightPlayer::GetLightPositions()
//
//	PURPOSE:	Get the flash light position and rotation...
//
// ----------------------------------------------------------------------- //

void CFlashLightPlayer::GetLightPositions(LTVector& vStartPos, LTVector& vEndPos, LTVector& vUOffset, LTVector& vROffset)
{
	vStartPos.Init();
	vEndPos.Init();
	vUOffset.Init();
	vROffset.Init();

	CMoveMgr* pMoveMgr = g_pGameClientShell->GetMoveMgr();
	if (!pMoveMgr) return;

	LTRotation rRot;

	if (pMoveMgr->GetVehicleMgr()->IsVehiclePhysics())
	{
		if (g_pGameClientShell->IsFirstPerson())
		{
			pMoveMgr->GetVehicleMgr()->GetVehicleLightPosRot(vStartPos, rRot);
		}
		else // 3rd person vehicle
		{
			// Get light pos on 3rd-person vehicle...

			HLOCALOBJ hPlayerObj = g_pLTClient->GetClientObject();
			if (hPlayerObj)
			{
				g_pLTClient->GetObjectRotation(hPlayerObj, &rRot);
				g_pLTClient->GetObjectPos(hPlayerObj, &vStartPos);
			}
		}
	}
	else if (g_pGameClientShell->IsFirstPerson())
	{
		HOBJECT hCamera = g_pGameClientShell->GetCamera();
		if (!hCamera) return;

		g_pLTClient->GetObjectRotation(hCamera, &rRot);
		g_pLTClient->GetObjectPos(hCamera, &vStartPos);
	}
	else // 3rd person
	{
		// Get light pos from 3rd-person model...

		HLOCALOBJ hPlayerObj = g_pLTClient->GetClientObject();
		if (hPlayerObj)
		{
			g_pLTClient->GetObjectRotation(hPlayerObj, &rRot);
			g_pLTClient->GetObjectPos(hPlayerObj, &vStartPos);
		}
	}

	LTVector vU, vR, vF;
    g_pLTClient->GetRotationVectors(&rRot, &vU, &vR, &vF);

	vEndPos = vStartPos + (vF * g_cvarFLMaxLightDist.GetFloat());

	if (g_pGameClientShell->IsFirstPerson())
	{
		vROffset = (vR * g_cvarFLBeamROffset.GetFloat());
		vUOffset = (vU * g_cvarFLBeamUOffset.GetFloat());
	}
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLightAI::CFlashLightAI()
//
//	PURPOSE:	Constructor
//
// ----------------------------------------------------------------------- //

CFlashLightAI::CFlashLightAI()
{
	m_hAI = LTNULL;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLightAI::~CFlashLightAI()
//
//	PURPOSE:	Destructor
//
// ----------------------------------------------------------------------- //

CFlashLightAI::~CFlashLightAI()
{
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLightAI::Init()
//
//	PURPOSE:	Initializes the flashlight
//
// ----------------------------------------------------------------------- //

void CFlashLightAI::Init(HOBJECT hAI)
{
	m_hAI = hAI;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLightAI::Update()
//
//	PURPOSE:	Update the flash light
//
// ----------------------------------------------------------------------- //

void CFlashLightAI::Update()
{
	if ( !m_hAI ) return;

	uint32 dwUsrFlags = 0;
	if ( LT_OK == g_pLTClient->GetObjectUserFlags(m_hAI, &dwUsrFlags) && (dwUsrFlags & USRFLG_AI_FLASHLIGHT) )
	{
		TurnOn();
	}
	else
	{
		TurnOff();
	}

	CFlashLight::Update();
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CFlashLightAI::GetLightPositions()
//
//	PURPOSE:	Get the flash light position and rotation...
//
// ----------------------------------------------------------------------- //

void CFlashLightAI::GetLightPositions(LTVector& vStartPos, LTVector& vEndPos, LTVector& vUOffset, LTVector& vROffset)
{
	if ( !m_hAI ) return;

	HMODELSOCKET hSocket;
	if ( LT_OK == g_pModelLT->GetSocket(m_hAI, "LeftHand", hSocket) )
	{
		LTransform tf;

		if ( LT_OK == g_pModelLT->GetSocketTransform(m_hAI, hSocket, tf, LTTRUE) )
		{
			LTVector vPos;
			LTRotation rRot;

			if ( LT_OK == g_pTransLT->Get(tf, vPos, rRot) )
			{
				LTVector vRight, vUp, vForward;
				if ( LT_OK == g_pMathLT->GetRotationVectors(rRot, vRight, vUp, vForward) )
				{
					vStartPos = vPos - vUp*4.0f + vForward*8.0f;
#if defined(__linux__)
                    if (!getenv("LT_FLASH_LEGACY") && !getenv("LT_NPCFLASH_LEGACY"))
                    {
                        // Cast from the same world-space lens that emits the
                        // visible beam. The old 200-unit endpoint could stop
                        // in mid-air even with a wall directly ahead.
                        static const float range = LTNPCFlashRange(getenv("LT_NPCFLASH_RANGE"));
                        vForward.Norm();
                        vEndPos = vStartPos + vForward*range;
                        vUOffset.Init();
                        vROffset.Init();
                        return;
                    }
#endif
					vEndPos = vPos + vForward*200.0f;
					vUOffset = vUp;
					vROffset = vRight;
#if defined(__linux__)
                    if (AlignedGuardFlashlight())
                    {
                        // Start at the original lens offset from the animated
                        // LeftHand socket. Cast along its forward axis FROM
                        // that point, and do not offset the visible ray again.
                        vEndPos = vStartPos + vForward*200.0f;
                        vUOffset.Init();
                        vROffset.Init();
                    }
#endif
				}
			}
		}
	}
}