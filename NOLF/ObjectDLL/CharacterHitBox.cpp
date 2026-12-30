// ----------------------------------------------------------------------- //
//
// MODULE  : CharacterHitBox.cpp
//
// PURPOSE : Character hit box object class implementation
//
// CREATED : 01/05/00
//
// (c) 2000 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //

#include "Stdafx.h"
#include "CharacterHitBox.h"
#include "AICoverMath.h"
#include "Character.h"
#include "Body.h"
#include "Projectile.h"
#include "ServerUtilities.h"
#include "CVarTrack.h"
#include "MsgIDs.h"
#include "ObjectMsgs.h"
#include "Attachments.h"
#include <cmath>
#include <cstdlib>

static CVarTrack g_vtShowNodeRadii;
static CVarTrack g_vtNodeRadiusUseOverride;
static CVarTrack g_vtHeadNodeRadius;
static CVarTrack g_vtTorsoNodeRadius;
static CVarTrack g_vtArmNodeRadius;
static CVarTrack g_vtLegNodeRadius;
static CVarTrack g_HitDebugTrack;

#define DFAULT_NODE_RADIUS	12.5f

BEGIN_CLASS(CCharacterHitBox)
END_CLASS_DEFAULT_FLAGS(CCharacterHitBox, GameBase, NULL, NULL, CF_HIDDEN)

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::CCharacterHitBox()
//
//	PURPOSE:	Constructor
//
// ----------------------------------------------------------------------- //

CCharacterHitBox::CCharacterHitBox() : GameBase(OT_NORMAL)
{
    m_hModel = LTNULL;
	m_vOffset.Init();
	m_bCanActivate = LTTRUE;
    m_bCoverPoseBounds = LTFALSE;
    m_vPoseModelPos.Init();
    m_fNextHitBoxTrace = 0.0f;

    m_NodeRadiusList.Init(LTTRUE);
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::~CCharacterHitBox()
//
//	PURPOSE:	Destructor
//
// ----------------------------------------------------------------------- //

CCharacterHitBox::~CCharacterHitBox()
{
}

// Check class before touching any CCharacterHitBox members. A stale record
// may have been reused for a different object, or for another actor's box.
CCharacterHitBox* CCharacterHitBox::ResolveOwned(HOBJECT hBox, HOBJECT hOwner)
{
    if (!hBox || !hOwner || !IsCharacterHitBox(hBox)) return LTNULL;
    CCharacterHitBox* box = (CCharacterHitBox*)g_pLTServer->HandleToObject(hBox);
    if (!box || box->m_hObject != hBox || box->m_hModel != hOwner) return LTNULL;
    return box;
}

HOBJECT CCharacterHitBox::FindOwned(HOBJECT hOwner)
{
    if (!hOwner) return LTNULL;
    // Rare recovery path only: prefer the existing box to creating a second.
    for (HOBJECT h = g_pLTServer->GetNextObject(LTNULL); h;
         h = g_pLTServer->GetNextObject(h))
        if (ResolveOwned(h, hOwner)) return h;
    return LTNULL;
}

LTBOOL CCharacterHitBox::HasValidOwner() const
{
    if (!m_hModel || !m_hObject) return LTFALSE;
    BaseClass* owner = g_pLTServer->HandleToObject(m_hModel);
    if (!owner || owner->m_hObject != m_hModel) return LTFALSE;
    if (IsCharacter(m_hModel))
        return ((CCharacter*)owner)->GetHitBox() == m_hObject;
    if (IsBody(m_hModel))
        return ((Body*)owner)->GetHitBox() == m_hObject;
    return LTFALSE;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::Setup()
//
//	PURPOSE:	Initialize object
//
// ----------------------------------------------------------------------- //

LTBOOL CCharacterHitBox::Init(HOBJECT hModel)
{
	if (!m_hObject || !hModel ||
        (!IsCharacter(hModel) && !IsBody(hModel))) return LTFALSE;

	m_hModel = hModel;

	// Set my flags...

    g_pLTServer->SetObjectFlags(m_hObject, FLAG_RAYHIT | FLAG_TOUCH_NOTIFY);
    // Initial SetDims can legitimately early-out when model dims are already
    // correct. Initialize the separate broad-phase box here as well.
    LTVector dims;
    g_pLTServer->GetObjectDims(hModel, &dims);
    if (IsCharacter(hModel)) dims *= 1.2f;
    if (dims.x > 0.0f && dims.y > 0.0f && dims.z > 0.0f)
        g_pLTServer->SetObjectDims(m_hObject, &dims);

	// Set our user flags to USRFLG_CHARACTER, so the client will process
	// us like a character (for intersect segments)...

    uint32 dwFlags = g_pLTServer->GetObjectUserFlags(m_hObject);
    g_pLTServer->SetObjectUserFlags(m_hObject, dwFlags | USRFLG_CHARACTER);

	if (!g_vtShowNodeRadii.IsInitted())
	{
        g_vtShowNodeRadii.Init(g_pLTServer, "HitBoxShowNodeRadii", LTNULL, 0.0f);
	}

	if (!g_vtNodeRadiusUseOverride.IsInitted())
	{
        g_vtNodeRadiusUseOverride.Init(g_pLTServer, "HitBoxNodeRadiusOverride", LTNULL, 0.0f);
	}

	if (!g_vtHeadNodeRadius.IsInitted())
	{
        g_vtHeadNodeRadius.Init(g_pLTServer, "HitBoxHeadNodeRadius", LTNULL, DFAULT_NODE_RADIUS);
	}

	if (!g_vtTorsoNodeRadius.IsInitted())
	{
        g_vtTorsoNodeRadius.Init(g_pLTServer, "HitBoxTorsoNodeRadius", LTNULL, DFAULT_NODE_RADIUS);
	}

	if (!g_vtArmNodeRadius.IsInitted())
	{
        g_vtArmNodeRadius.Init(g_pLTServer, "HitBoxArmNodeRadius", LTNULL, DFAULT_NODE_RADIUS);
	}

	if (!g_vtLegNodeRadius.IsInitted())
	{
        g_vtLegNodeRadius.Init(g_pLTServer, "HitBoxLegNodeRadius", LTNULL, DFAULT_NODE_RADIUS);
	}

	if (!g_HitDebugTrack.IsInitted())
	{
        g_HitDebugTrack.Init(g_pLTServer, "HitDebug", LTNULL, 0.0f);
	}

	SetNextUpdate(0.0f);

    return LTTRUE;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::EngineMessageFn
//
//	PURPOSE:	Handle engine messages
//
// ----------------------------------------------------------------------- //

uint32 CCharacterHitBox::EngineMessageFn(uint32 messageID, void *pData, LTFLOAT fData)
{
	switch(messageID)
	{
		case MID_SAVEOBJECT:
		{
			Save((HMESSAGEWRITE)pData);
		}
		break;

		case MID_LOADOBJECT:
		{
			Load((HMESSAGEREAD)pData);
		}
		break;

		default : break;
	}

	return GameBase::EngineMessageFn(messageID, pData, fData);
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::ObjectMessageFn
//
//	PURPOSE:	Handle object-to-object messages
//
// ----------------------------------------------------------------------- //

uint32 CCharacterHitBox::ObjectMessageFn(HOBJECT hSender, uint32 messageID, HMESSAGEREAD hRead)
{
    // Never forward a message through an orphaned or misowned hitbox.

	if (HasValidOwner())
	{
		BaseClass* pBase = g_pLTServer->HandleToObject(m_hModel);
		if (pBase)
		{
			pBase->ObjectMessageFn(hSender, messageID, hRead);
		}
	}

	return GameBase::ObjectMessageFn(hSender, messageID, hRead);
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::GetBoundingBoxColor()
//
//	PURPOSE:	Get the color of the bounding box
//
// ----------------------------------------------------------------------- //

LTVector CCharacterHitBox::GetBoundingBoxColor()
{
    return LTVector(1.0, 1.0, 0.0);
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::HandleImpact()
//
//	PURPOSE:	Handle a vector impacting on us
//
// ----------------------------------------------------------------------- //

LTBOOL CCharacterHitBox::HandleImpact(CProjectile* pProj, IntersectInfo & iInfo,
                                     LTVector vDir, LTVector & vFrom, const LTVector& vTo)
{
    if (!pProj || !HasValidOwner()) return LTFALSE;

    LTBOOL bHitSomething = LTTRUE;
	ModelNode eModelNode = eModelNodeInvalid;

	if (UsingHitDetection())
	{
		StartTimingCounter();

		if ( g_pGameServerShell->GetGameType() == SINGLE && IsPlayer(m_hModel) )
		{
			bHitSomething = LTTRUE;
			iInfo.m_hObject = m_hModel;
			eModelNode = (ModelNode)0;
		}
		else
		{
			bHitSomething = HandleVectorImpact(pProj, iInfo, vDir, vFrom, vTo, eModelNode);
		}

		EndTimingCounter("CCharacterHitBox::HandleImpact()");

		// Did we hit something?

		if (bHitSomething)
		{
			// This is the object that *really* got hit...

			if (eModelNode != eModelNodeInvalid)
			{
				SetModelNodeLastHit(eModelNode);
				ModelSkeleton eModelSkeleton = GetModelSkeleton();

				// Don't adjust damage on players (unless it is
				// multiplayer?)...

				if ( IsCharacter(iInfo.m_hObject) )
				{
                    CCharacter* pCharacter = (CCharacter*)g_pLTServer->HandleToObject(iInfo.m_hObject);
					pProj->AdjustDamage(pCharacter->ComputeDamageModifier(eModelNode));
				}
			}
		}
	}

	return bHitSomething;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::HandleVectorImpact()
//
//	PURPOSE:	Handle being hit by a vector
//
// Peter Higley method...
//
// ----------------------------------------------------------------------- //

// Only geometry that can obstruct the visible part of a character. The
// usual vector query still owns penetration, friendly-fire and attachments.
static LTBOOL CoverGeometryFilter(HOBJECT hObject, void* pUserData)
{
    if (!hObject || hObject == (HOBJECT)pUserData ||
        IsCharacter(hObject) || IsBody(hObject) || IsCharacterHitBox(hObject) ||
        IsKindOf(hObject, "Intelligence"))
        return LTFALSE;
    return (g_pLTServer->GetObjectFlags(hObject) & (FLAG_SOLID | FLAG_RAYHIT)) != 0;
}

static bool CoverNodeVisible(const LTVector& from, const LTVector& entry,
                             HOBJECT hShooter)
{
    if ((entry - from).MagSqr() < 0.0001f) return true;
    IntersectQuery query;
    IntersectInfo obstruction;
    query.m_From = from;
    query.m_To = entry;
    query.m_Flags = INTERSECT_OBJECTS | IGNORE_NONSOLID | INTERSECT_HPOLY;
    query.m_FilterFn = CoverGeometryFilter;
    query.m_pUserData = hShooter;
    return !g_pLTServer->IntersectSegment(&query, &obstruction);
}

LTBOOL CCharacterHitBox::HandleVectorImpact(CProjectile* pProj, IntersectInfo& iInfo, LTVector& vDir,
                                           LTVector& vFrom, const LTVector& vTo, ModelNode& eModelNode)
{
	ModelSkeleton eModelSkeleton = GetModelSkeleton();

	// This algorithm may need to change since our dims are probably much
	// bigger than the model's actual dims...

    LTVector vObjDims;
    g_pLTServer->GetObjectDims(m_hObject, &vObjDims);

	int cNodes = g_pModelButeMgr->GetSkeletonNumNodes(eModelSkeleton);
    const char* szNodeName = LTNULL;

	ModelNode aHitNodes[64];
    float aEntryDist[64];
    float chosenEntry = 0.0f;
    const float segmentLength = vDir.Dot(vTo - vFrom);
	int cHitNodes = 0;

	{for (int iNode = 0; iNode < cNodes; iNode++)
	{
		ModelNode eCurrentNode = (ModelNode)iNode;
		szNodeName = g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, eCurrentNode);

		if (szNodeName)
		{
            ILTModel* pModelLT = g_pLTServer->GetModelLT();

			HMODELNODE hNode;
			if (pModelLT->GetNode(m_hModel, (char*)szNodeName, hNode) != LT_OK) continue;

			LTransform transform;
            if (pModelLT->GetNodeTransform(m_hModel, hNode, transform, LTTRUE) != LT_OK) continue;

            LTVector vPos;
            LTRotation rRot;
            ILTTransform* pTransLT = g_pLTServer->GetTransformLT();
			pTransLT->Get(transform, vPos, rRot);

            LTFLOAT fNodeRadius = GetNodeRadius(eModelSkeleton, eCurrentNode);

            const LTVector vRelativeNodePos = vPos - (m_bCoverPoseBounds ? vFrom : iInfo.m_Point);

			// Distance along ray to point of closest approach to node point

            const LTFLOAT fRayDist = vDir.Dot(vRelativeNodePos);
            const LTFLOAT fDistSqr = (vDir*fRayDist - vRelativeNodePos).MagSqr();

            float entry = 0.0f;
            bool hit = fDistSqr < fNodeRadius*fNodeRadius;
            if (m_bCoverPoseBounds)
            {
                hit = AICoverMath::SphereEntry(fRayDist, fDistSqr, fNodeRadius,
                                              segmentLength, entry);
                if (hit && !CoverNodeVisible(vFrom, vFrom + vDir*entry, pProj->GetFiredFrom()))
                    hit = false;
            }
            if (hit && cHitNodes < 64)
            {
                aEntryDist[cHitNodes] = entry;
                aHitNodes[cHitNodes++] = (ModelNode)iNode;
            }
		}
	}}

	// Find highest priority node we hit

    LTFLOAT fMaxPriority = (LTFLOAT)(-INT_MAX);

	if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
        g_pLTServer->CPrint("Checking hit nodes..................");

	{for ( int iNode = 0 ; iNode < cHitNodes ; iNode++ )
	{
		if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
            g_pLTServer->CPrint("Hit ''%s'' node", g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, (ModelNode)aHitNodes[iNode]));

        LTFLOAT fPriority = g_pModelButeMgr->GetSkeletonNodeHitPriority(eModelSkeleton, (ModelNode)aHitNodes[iNode]);
		if ( fPriority > fMaxPriority )
		{
			eModelNode = (ModelNode)aHitNodes[iNode];
			fMaxPriority = fPriority;
            chosenEntry = aEntryDist[iNode];
		}
	}}

	// Did we hit something?

	if (eModelNode != eModelNodeInvalid)
	{
		if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
            g_pLTServer->CPrint("...........using ''%s''", g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, eModelNode));

		// Set the hit object as us ... attachments may change this

		iInfo.m_hObject = m_hModel;
        if (m_bCoverPoseBounds) iInfo.m_Point = vFrom + vDir*chosenEntry;

		// Let the character/body prop's attachments handle the impact...

		CAttachments* pAttachments = GetAttachments();;

		if (pAttachments)
		{
			pAttachments->HandleProjectileImpact(pProj, iInfo, vDir, vFrom, eModelSkeleton, eModelNode);
		}

        return LTTRUE;
	}

	if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
        g_pLTServer->CPrint("....................hit nothing");

	//
	// Shot didn't hit box, propagate through box and return that point in
	// vFrom
	//

	// This projects from intersected box face to the opposing face
	//  This assumes axis-aligned boxes.  To get a more general technique
	//	replace every z with a dot product with the forward vector, every
	//	x with a dot product with the right vector, and every y with a dot
	//	product with the up vector ("every x/y/z" doesn't include vObjDim)
/*
    LTVector vProjection(0.0f,0.0f,0.0f);
    LTVector vAbsDir((float)fabs(vDir.x),(float)fabs(vDir.y),(float)fabs(vDir.z));

	if (vAbsDir.x > vAbsDir.y && vAbsDir.x > vAbsDir.z)
	{
		VEC_MULSCALAR(vProjection, vDir, vObjDims.x*2.0f/vAbsDir.x);
	}
	else if (vAbsDir.y > vAbsDir.x  && vAbsDir.y > vAbsDir.z)
	{
		VEC_MULSCALAR(vProjection, vDir, vObjDims.y*2.0f/vAbsDir.y);
	}
	else if (vAbsDir.z > vAbsDir.x  && vAbsDir.z > vAbsDir.y)
	{
		VEC_MULSCALAR(vProjection, vDir, vObjDims.z*2.0f/vAbsDir.z);
	}
*/
	vFrom = iInfo.m_Point + vDir*(m_bCoverPoseBounds ? 0.01f : 5.0f);

    return LTFALSE;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::DidProjectileImpact()
//
//	PURPOSE:	See if the projectile actually hit us
//
// ----------------------------------------------------------------------- //

LTBOOL CCharacterHitBox::DidProjectileImpact(CProjectile* pProjectile)
{
    if (!pProjectile || !HasValidOwner()) return LTFALSE;

	// Test for simple hit case...
	if (!pProjectile->CanTestImpact()) return LTTRUE;
	if (g_pGameServerShell->GetGameType() == SINGLE && IsPlayer(m_hModel)) return LTTRUE;

	ModelSkeleton eModelSkeleton = GetModelSkeleton();

	// This algorithm may need to change since our dims are probably much
	// bigger than the model's actual dims...

    LTVector vObjDims;
    g_pLTServer->GetObjectDims(m_hObject, &vObjDims);

	int cNodes = g_pModelButeMgr->GetSkeletonNumNodes(eModelSkeleton);
    const char* szNodeName = LTNULL;

	ModelNode aHitNodes[64];
	int cHitNodes = 0;

	const LTVector& vFirePos = pProjectile->GetFirePos();
	const LTVector& vFireDir = pProjectile->GetFireDir();

	{for (int iNode = 0; iNode < cNodes; iNode++)
	{
		ModelNode eCurrentNode = (ModelNode)iNode;
		szNodeName = g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, eCurrentNode);

		if (szNodeName)
		{
            ILTModel* pModelLT = g_pLTServer->GetModelLT();

			HMODELNODE hNode;
			pModelLT->GetNode(m_hModel, (char*)szNodeName, hNode);

			LTransform transform;
            pModelLT->GetNodeTransform(m_hModel, hNode, transform, LTTRUE);

            LTVector vPos;
            LTRotation rRot;
            ILTTransform* pTransLT = g_pLTServer->GetTransformLT();
			pTransLT->Get(transform, vPos, rRot);

            LTFLOAT fNodeRadius = GetNodeRadius(eModelSkeleton, eCurrentNode);

            const LTVector vRelativeNodePos = vPos - vFirePos;

			// Distance along ray to point of closest approach to node point

            const LTFLOAT fRayDist = vFireDir.Dot(vRelativeNodePos);
            const LTFLOAT fDistSqr = (vFireDir*fRayDist - vRelativeNodePos).MagSqr();

			if (fDistSqr < fNodeRadius*fNodeRadius)
			{
				aHitNodes[cHitNodes++] = (ModelNode)iNode;
			}
		}
	}}

	// Find highest priority node we hit

    LTFLOAT fMaxPriority = (LTFLOAT)(-INT_MAX);

	if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
        g_pLTServer->CPrint("Checking hit nodes..................");

	ModelNode eModelNode = eModelNodeInvalid;

	{for ( int iNode = 0 ; iNode < cHitNodes ; iNode++ )
	{
		if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
            g_pLTServer->CPrint("Hit ''%s'' node", g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, (ModelNode)aHitNodes[iNode]));

        LTFLOAT fPriority = g_pModelButeMgr->GetSkeletonNodeHitPriority(eModelSkeleton, (ModelNode)aHitNodes[iNode]);
		if ( fPriority > fMaxPriority )
		{
			eModelNode = (ModelNode)aHitNodes[iNode];
			fMaxPriority = fPriority;
		}
	}}

	// Did we hit something?

	if (eModelNode != eModelNodeInvalid)
	{
		if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
            g_pLTServer->CPrint("...........using ''%s''", g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, eModelNode));

		// Set our last hit node

		SetModelNodeLastHit(eModelNode);

		// Adjust damage

		ModelSkeleton eModelSkeleton = GetModelSkeleton();

		if ( IsCharacter(m_hModel) )
		{
            CCharacter* pCharacter = (CCharacter*)g_pLTServer->HandleToObject(m_hModel);
			pProjectile->AdjustDamage(pCharacter->ComputeDamageModifier(eModelNode));
		}

        return LTTRUE;
	}

	if ( g_HitDebugTrack.GetFloat(0.0f) == 1.0f )
        g_pLTServer->CPrint("....................hit nothing");

    return LTFALSE;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::GetNodeRadius()
//
//	PURPOSE:	Get the model node's radius
//
// ----------------------------------------------------------------------- //

LTFLOAT CCharacterHitBox::GetNodeRadius(ModelSkeleton eModelSkeleton,
									   ModelNode eModelNode)
{
    LTFLOAT fRadius = g_pModelButeMgr->GetSkeletonNodeHitRadius(eModelSkeleton, eModelNode);

	// See if we're overriding the radius...

	if (g_vtNodeRadiusUseOverride.GetFloat())
	{
		HitLocation eLocation =	g_pModelButeMgr->GetSkeletonNodeLocation(eModelSkeleton, eModelNode);
		switch (eLocation)
		{
			case HL_HEAD :
				fRadius = g_vtHeadNodeRadius.GetFloat();
			break;

			case HL_TORSO :
				fRadius = g_vtTorsoNodeRadius.GetFloat();
			break;

			case HL_ARM :
				fRadius = g_vtArmNodeRadius.GetFloat();
			break;

			case HL_LEG :
				fRadius = g_vtLegNodeRadius.GetFloat();
			break;

			default :
				fRadius = DFAULT_NODE_RADIUS;
			break;
		}
	}

	return fRadius;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::GetAttachments()
//
//	PURPOSE:	Get our model's attachments
//
// ----------------------------------------------------------------------- //

CAttachments* CCharacterHitBox::GetAttachments()
{
    if (!m_hModel) return LTNULL;

    CAttachments* pAttachments = LTNULL;

	if (IsCharacter(m_hModel))
	{
        CCharacter* pChar = (CCharacter*) g_pLTServer->HandleToObject(m_hModel);
		if (pChar)
		{
			pAttachments = pChar->GetAttachments();
		}
	}
	else if (IsBody(m_hModel))
	{
        Body* pProp = (Body*) g_pLTServer->HandleToObject(m_hModel);
		if (pProp)
		{
			pAttachments = pProp->GetAttachments();
		}
	}

	return pAttachments;
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::GetModelSkeleton()
//
//	PURPOSE:	Get our model's skeleton
//
// ----------------------------------------------------------------------- //

ModelSkeleton CCharacterHitBox::GetModelSkeleton()
{
	if (!m_hModel) return eModelSkeletonInvalid;

	ModelSkeleton eModelSkeleton = eModelSkeletonInvalid;

	if (IsCharacter(m_hModel))
	{
        CCharacter* pChar = (CCharacter*) g_pLTServer->HandleToObject(m_hModel);
		if (pChar)
		{
			eModelSkeleton = pChar->GetModelSkeleton();
		}
	}
	else if (IsBody(m_hModel))
	{
        Body* pProp = (Body*) g_pLTServer->HandleToObject(m_hModel);
		if (pProp)
		{
			eModelSkeleton = pProp->GetModelSkeleton();
		}
	}

	return eModelSkeleton;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::SetModelNodeLastHit()
//
//	PURPOSE:	Set our model's last hit node
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::SetModelNodeLastHit(ModelNode eModelNode)
{
	if (!m_hModel) return;

	if (IsCharacter(m_hModel))
	{
        CCharacter* pChar = (CCharacter*) g_pLTServer->HandleToObject(m_hModel);
		if (pChar)
		{
			pChar->SetModelNodeLastHit(eModelNode);
		}
	}
	else if (IsBody(m_hModel))
	{
        Body* pBody = (Body*) g_pLTServer->HandleToObject(m_hModel);
		if (pBody)
		{
			pBody->SetModelNodeLastHit(eModelNode);
		}
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::UsingHitDetection()
//
//	PURPOSE:	Are we using hit detection?
//
// ----------------------------------------------------------------------- //

LTBOOL CCharacterHitBox::UsingHitDetection()
{
    if (!m_hModel) return LTFALSE;

	if (IsCharacter(m_hModel))
	{
        CCharacter* pChar = (CCharacter*) g_pLTServer->HandleToObject(m_hModel);
		if (pChar)
		{
			return pChar->UsingHitDetection();
		}
	}

    return LTTRUE;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::CreateNodeRadiusModels()
//
//	PURPOSE:	Create models representing the model node radii
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::CreateNodeRadiusModels()
{
	if (!m_hModel) return;

	ModelSkeleton eModelSkeleton = GetModelSkeleton();

	int cNodes = g_pModelButeMgr->GetSkeletonNumNodes(eModelSkeleton);
    const char* szNodeName = LTNULL;

	for (int iNode = 0; iNode < cNodes; iNode++)
	{
		ModelNode eCurrentNode = (ModelNode)iNode;
		szNodeName = g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, eCurrentNode);

		if (szNodeName)
		{
            ILTModel* pModelLT = g_pLTServer->GetModelLT();

			HMODELNODE hNode;
			pModelLT->GetNode(m_hModel, (char*)szNodeName, hNode);

            LTransform transform;
            pModelLT->GetNodeTransform(m_hModel, hNode, transform, LTTRUE);

            LTVector vPos;
            LTRotation rRot;
            ILTTransform* pTransLT = g_pLTServer->GetTransformLT();
			pTransLT->Get(transform, vPos, rRot);

			// Create the radius model...

			ObjectCreateStruct theStruct;
			INIT_OBJECTCREATESTRUCT(theStruct);

			theStruct.m_Pos = vPos;
			SAFE_STRCPY(theStruct.m_Filename, "SFX\\Expl\\Models\\264.abc");
			theStruct.m_Flags = FLAG_VISIBLE;
			theStruct.m_ObjectType = OT_MODEL;

            HCLASS hClass = g_pLTServer->GetClass("BaseClass");
            LPBASECLASS pModel = g_pLTServer->CreateObject(hClass, &theStruct);
			if (!pModel) return;

            LTFLOAT fNodeRadius = GetNodeRadius(eModelSkeleton, eCurrentNode);

            LTVector vScale;
			vScale.Init(fNodeRadius, fNodeRadius, fNodeRadius);
            g_pLTServer->ScaleObject(pModel->m_hObject, &vScale);

			NodeRadiusStruct* pNRS = debug_new(NodeRadiusStruct);

			pNRS->eNode	 = eCurrentNode;
			pNRS->hModel = pModel->m_hObject;

			// Add the model to our list...

			m_NodeRadiusList.AddTail(pNRS);
		}
	}
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::RemoveNodeRadiusModels()
//
//	PURPOSE:	Remove models representing the model node radii
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::RemoveNodeRadiusModels()
{
	if (m_NodeRadiusList.GetLength())
	{
		m_NodeRadiusList.Clear();
	}
}

// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::UpdateNodeRadiusModels()
//
//	PURPOSE:	Update models representing the model node radii
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::UpdateNodeRadiusModels()
{
	if (!m_hModel) return;

	// Create the models if necessary...

	if (!m_NodeRadiusList.GetLength())
	{
		CreateNodeRadiusModels();
	}


	ModelSkeleton eModelSkeleton = GetModelSkeleton();
    const char* szNodeName = LTNULL;

	NodeRadiusStruct** pNRS = m_NodeRadiusList.GetItem(TLIT_FIRST);
	while (pNRS && *pNRS && (*pNRS)->hModel)
	{
        ILTModel* pModelLT = g_pLTServer->GetModelLT();

		szNodeName = g_pModelButeMgr->GetSkeletonNodeName(eModelSkeleton, (*pNRS)->eNode);

		HMODELNODE hNode;
		pModelLT->GetNode(m_hModel, (char*)szNodeName, hNode);

		LTransform transform;
        pModelLT->GetNodeTransform(m_hModel, hNode, transform, LTTRUE);

        LTVector vPos;
        LTRotation rRot;
        ILTTransform* pTransLT = g_pLTServer->GetTransformLT();
		pTransLT->Get(transform, vPos, rRot);

        g_pLTServer->SetObjectPos((*pNRS)->hModel, &vPos);

        LTFLOAT fNodeRadius = GetNodeRadius(eModelSkeleton, (*pNRS)->eNode);

        LTVector vScale;
		vScale.Init(fNodeRadius, fNodeRadius, fNodeRadius);
        g_pLTServer->ScaleObject((*pNRS)->hModel, &vScale);

		pNRS = m_NodeRadiusList.GetItem(TLIT_NEXT);
	}
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::Update()
//
//	PURPOSE:	Update our position
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::Update()
{
    if (!HasValidOwner()) return;

    LTVector vPos, vMyPos;
    g_pLTServer->GetObjectPos(m_hModel, &vPos);
	g_pLTServer->GetObjectPos(m_hObject, &vMyPos);

    // Repair an empty/invalid restored broad-phase box, not a deliberately
    // disabled ray flag or a valid authored/pose-specific box.
    LTVector dims;
    g_pLTServer->GetObjectDims(m_hObject, &dims);
    if (IsCharacter(m_hModel) && (g_pLTServer->GetObjectFlags(m_hObject) & FLAG_RAYHIT) &&
        (!(dims.x > 0.0f && dims.y > 0.0f && dims.z > 0.0f) ||
         !std::isfinite(dims.x) || !std::isfinite(dims.y) || !std::isfinite(dims.z)))
    {
        g_pLTServer->GetObjectDims(m_hModel, &dims);
        if (IsCharacter(m_hModel)) dims *= 1.2f;
        if (dims.x > 0.0f && dims.y > 0.0f && dims.z > 0.0f &&
            std::isfinite(dims.x) && std::isfinite(dims.y) && std::isfinite(dims.z))
        {
            g_pLTServer->SetObjectDims(m_hObject, &dims);
            g_pLTServer->CPrint("[HITBOX] repaired empty dimensions for %s",
                                g_pLTServer->GetObjectName(m_hModel));
        }
    }

    if (m_bCoverPoseBounds)
    {
        // Preserve the calculated pose bounds if scripted movement shifts
        // the model between animation updates.
        const LTVector delta = vPos - m_vPoseModelPos;
        if (delta.MagSqr() > 0.0001f)
        {
            LTVector moved = vMyPos + delta;
            g_pLTServer->SetObjectPos(m_hObject, &moved);
            m_vPoseModelPos = vPos;
        }
    }
    else
    {
        vPos += m_vOffset;
        if ((vPos - vMyPos).MagSqr() > 0.1)
            g_pLTServer->SetObjectPos(m_hObject, &vPos);
    }

    // Targeted debug output, at most once per second per matching actor.
    static const char* trace = getenv("LT_HITBOXTRACE");
    if (trace && *trace)
    {
        const char* name = g_pLTServer->GetObjectName(m_hModel);
        const float now = g_pLTServer->GetTime();
        if (name && (strcmp(trace, "*") == 0 || strstr(name, trace)) &&
            now >= m_fNextHitBoxTrace)
        {
            m_fNextHitBoxTrace = now + 1.0f;
            LTVector center, half;
            g_pLTServer->GetObjectPos(m_hObject, &center);
            g_pLTServer->GetObjectDims(m_hObject, &half);
            g_pLTServer->GetObjectPos(m_hModel, &vPos);
            g_pLTServer->CPrint("[HITBOX] t=%.3f %s model=(%.1f %.1f %.1f) box=(%.1f %.1f %.1f) half=(%.1f %.1f %.1f) flags=0x%x pose=%d",
                now, name, vPos.x, vPos.y, vPos.z, center.x, center.y, center.z,
                half.x, half.y, half.z, (unsigned)g_pLTServer->GetObjectFlags(m_hObject), (int)m_bCoverPoseBounds);
        }
    }

	// See if we should show our model node radii...

	if (g_vtShowNodeRadii.GetFloat())
	{
		UpdateNodeRadiusModels();
	}
	else
	{
		RemoveNodeRadiusModels();
	}
}



// The old hitbox was a fixed 1.2x physics AABB around the model origin.
// In cover animations the posed bones can extend beyond it. Include the
// existing authored hit spheres, without changing their radius or damage.
// Called for human AI in cover, scripted, locked or transition poses.
void CCharacterHitBox::UpdateCoverPoseBounds(LTBOOL bCover)
{
    if (!HasValidOwner()) return;

    static const bool off = getenv("LT_LEGACYCOVERHITBOX") != NULL;
    if (off) return;
    bCover = bCover && UsingHitDetection();

    LTVector center, dims;
    g_pLTServer->GetObjectPos(m_hModel, &center);
    m_vPoseModelPos = center;
    center += m_vOffset;
    g_pLTServer->GetObjectDims(m_hModel, &dims);
    dims *= 1.2f;
    LTVector lo = center - dims;
    LTVector hi = center + dims;

    if (bCover)
    {
        const ModelSkeleton skeleton = GetModelSkeleton();
        const int count = g_pModelButeMgr->GetSkeletonNumNodes(skeleton);
        ILTModel* model = g_pLTServer->GetModelLT();
        for (int i = 0; i < count; ++i)
        {
            const ModelNode id = (ModelNode)i;
            const char* name = g_pModelButeMgr->GetSkeletonNodeName(skeleton, id);
            const float radius = GetNodeRadius(skeleton, id);
            if (!name || !(radius > 0.0f) || !std::isfinite(radius)) continue;
            HMODELNODE node;
            LTransform transform;
            if (model->GetNode(m_hModel, (char*)name, node) != LT_OK ||
                model->GetNodeTransform(m_hModel, node, transform, LTTRUE) != LT_OK) continue;
            LTVector p;
            if (g_pLTServer->GetTransformLT()->GetPos(transform, p) != LT_OK) continue;
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
            for (int axis = 0; axis < 3; ++axis)
                AICoverMath::IncludeSphere(p[axis], radius, lo[axis], hi[axis]);
        }
    }

    // The box is only the broad phase. Its original shape is restored as
    // soon as the pose no longer needs it, with no change to physical movement dims.
    const LTVector pos = (lo + hi) * 0.5f;
    LTVector half = (hi - lo) * 0.5f;
    LTVector currentPos, currentDims;
    g_pLTServer->GetObjectPos(m_hObject, &currentPos);
    g_pLTServer->GetObjectDims(m_hObject, &currentDims);
    if ((half - currentDims).MagSqr() > 0.0001f)
        g_pLTServer->SetObjectDims(m_hObject, &half);
    if ((pos - currentPos).MagSqr() > 0.0001f)
    {
        LTVector newPos = pos;
        g_pLTServer->SetObjectPos(m_hObject, &newPos);
    }
    m_bCoverPoseBounds = bCover;
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::Save
//
//	PURPOSE:	Save the object
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::Save(HMESSAGEWRITE hWrite)
{
	if (!hWrite) return;

    g_pLTServer->WriteToLoadSaveMessageObject(hWrite, m_hModel);
    g_pLTServer->WriteToMessageVector(hWrite, &m_vOffset);
    g_pLTServer->WriteToMessageByte(hWrite, m_bCanActivate);
}


// ----------------------------------------------------------------------- //
//
//	ROUTINE:	CCharacterHitBox::Load
//
//	PURPOSE:	Load the object
//
// ----------------------------------------------------------------------- //

void CCharacterHitBox::Load(HMESSAGEREAD hRead)
{
	if (!hRead) return;

    g_pLTServer->ReadFromLoadSaveMessageObject(hRead, &m_hModel);
    g_pLTServer->ReadFromMessageVector(hRead, &m_vOffset);
    m_bCanActivate = g_pLTServer->ReadFromMessageByte(hRead);
    m_fNextHitBoxTrace = 0.0f;
}