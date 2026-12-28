// PopupText.cpp: implementation of the CPopupText class.
//
//////////////////////////////////////////////////////////////////////

#include "Stdafx.h"
#include "PopupText.h"
#include "InterfaceMgr.h"
#include "GameClientShell.h"
#include "VarTrack.h"
#include <cstdio>
#include <cstdlib>

VarTrack	g_vtPopupAdjust;

#define INVALID_ANI	((HMODELANIM)-1)

namespace
{
    LTVector g_vPos;
	HLTCOLOR hTextColor;
}

static void UpdateModelPos(HOBJECT hObj, int key)
{
    LTFLOAT fIncValue = 0.005f;

	LTVector vPos;
	g_pLTClient->GetObjectPos(hObj, &vPos);

	float fDirOffset = 0.0f;

	// Move model forward or backwards...

	if ((key == VK_LEFT) || (key == VK_RIGHT))
	{
		fIncValue = (key == VK_LEFT ? -fIncValue : fIncValue);
		fDirOffset += fIncValue;
	}


	float fDirUOffset = 0.0f;

	// Move the model up/down

	if ((key == VK_UP) || (key == VK_DOWN))
	{
		fIncValue = (key == VK_DOWN) ? -fIncValue : fIncValue;
		fDirUOffset += fIncValue;
	}

	vPos.z += fDirOffset;
	vPos.y += fDirUOffset;

	// Okay, set the new position...

	if (fDirOffset || fDirUOffset)
	{
		g_pLTClient->SetObjectPos(hObj, &vPos, LTTRUE);
		g_pLTClient->CPrint("Popup pos = %f, %f, %f", vPos.x, vPos.y, vPos.z);
	}
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CPopupText::CPopupText()
{
	m_bVisible			= LTFALSE;

    m_hForeSurf         = LTNULL;
    m_pForeFont         = LTNULL;
}



CPopupText::~CPopupText()
{
	Term();
}


void CPopupText::Init()
{
    g_vtPopupAdjust.Init(g_pLTClient, "PopupAdjust", NULL, 0.0f);

	m_rcRect		= g_pLayoutMgr->GetPopupTextRect();

	m_pForeFont		= g_pInterfaceResMgr->GetMsgForeFont();

	m_nLineHeight	= m_pForeFont->GetHeight();

	m_bVisible		= LTFALSE;
	m_dwWidth		= 0;
	m_dwHeight		= 0;

	hTextColor = g_pLayoutMgr->GetPopupTextTint();
}

void CPopupText::Term()
{
	if (m_bVisible)
	{
		Clear();
	}

	if (m_hForeSurf)
	{
        g_pLTClient->DeleteSurface(m_hForeSurf);
        m_hForeSurf = LTNULL;
	}
}

void CPopupText::ClearSurfaces()
{
	if (!m_hForeSurf) return;
	uint32 dwWidth  = 0;
	uint32 dwHeight  = 0;
	g_pLTClient->GetSurfaceDims(m_hForeSurf,&dwWidth,&dwHeight);
    LTRect rcFore(0,0, dwWidth, dwHeight);
    g_pLTClient->FillRect(m_hForeSurf, &rcFore, LTNULL);
	g_pLTClient->OptimizeSurface(m_hForeSurf, LTNULL);
}


void CPopupText::ShowText(int nStringId)
{
	HSTRING hText = g_pLTClient->FormatString(nStringId);
	if (!hText) return;
	const char* pText = g_pLTClient->GetStringData(hText);
	const std::string text = pText ? pText : "";
	g_pLTClient->FreeString(hText);
	if (text.empty() || !m_pForeFont) return;

	uint32 w = 640, h = 480;
	g_pLTClient->GetSurfaceDims(g_pLTClient->GetScreenSurface(), &w, &h);
	m_ReadingRect = LTPopupLayout::ReadingRect((int)w, (int)h,
		m_rcRect.left, m_rcRect.top, m_rcRect.right);
	const int width = m_ReadingRect.right - m_ReadingRect.left - 1; // shadow
	const int height = m_ReadingRect.bottom - m_ReadingRect.top - 1;
	if (width <= 0 || height <= 0 || m_nLineHeight <= 0) return;

	// Measure real glyphs, not the font manager's estimates for formatted
	// text. Use exactly these same lines for rendering.
	auto measure = [&](const std::string& line) {
		if (line.empty()) return 0;
		HSTRING hLine = g_pLTClient->CreateString(const_cast<char*>(line.c_str()));
		if (!hLine) return 0;
		int result = m_pForeFont->GetTextExtents(hLine).x;
		g_pLTClient->FreeString(hLine);
		return result;
	};
	m_Lines = LTPopupLayout::Wrap(text, width, measure);
	m_nTextWidth = 1;
	for (const auto& line : m_Lines)
		m_nTextWidth = std::max(m_nTextWidth, line.width);
	m_nTextWidth = std::min(m_nTextWidth, width);
	const int pitch = m_nLineHeight + std::max(2, m_nLineHeight / 6);
	m_nLinesPerPage = LTPopupLayout::LinesPerPage(height, pitch, (int)m_Lines.size());
	const int pages = ((int)m_Lines.size() + m_nLinesPerPage - 1) / m_nLinesPerPage;
	if (pages > 1)
		m_nTextWidth = width; // reserve room for the navigation hint
	if (std::getenv("LT_POPUPTRACE"))
		std::fprintf(stderr, "[POPUP] id=%d screen=%ux%u rect=%d,%d-%d,%d bytes=%zu lines=%zu pages=%d\n",
			nStringId, w, h, m_ReadingRect.left, m_ReadingRect.top,
			m_ReadingRect.right, m_ReadingRect.bottom, text.size(), m_Lines.size(), pages);

	if (!DrawPage(0)) return;
	m_bVisible = LTTRUE;

	if (g_pInterfaceMgr)
	{
		g_pGameClientShell->GetWeaponModel()->Disable(LTTRUE);
		g_pInterfaceMgr->EnableCrosshair(LTFALSE);
	}

	m_nKey = GetCommandKey(COMMAND_ID_ACTIVATE);
}

// Render just the current page. No full-screen buffer and no per-frame text
// wrapping. Use the existing MASK/ADD compositor for the text and shadow.
bool CPopupText::DrawPage(int page)
{
	if (m_Lines.empty()) return false;
	const int count = (int)m_Lines.size();
	const int pages = (count + m_nLinesPerPage - 1) / m_nLinesPerPage;
	page = std::max(0, std::min(page, pages - 1));
	const int first = page * m_nLinesPerPage;
	const int last = std::min(first + m_nLinesPerPage, count);
	const int pitch = m_nLineHeight + std::max(2, m_nLineHeight / 6);
	const int height = (last - first + (pages > 1 ? 1 : 0)) * pitch;
	HSURFACE hPage = g_pLTClient->CreateSurface(m_nTextWidth, height);
	if (!hPage) return false;
	if (m_hForeSurf) g_pLTClient->DeleteSurface(m_hForeSurf);
	m_hForeSurf = hPage;
	m_dwWidth = (uint32)m_nTextWidth;
	m_dwHeight = (uint32)height;
	ClearSurfaces();
	m_pos.x = m_ReadingRect.left + (m_ReadingRect.right - m_ReadingRect.left - 1 - m_nTextWidth) / 2;
	m_pos.y = m_ReadingRect.top;
	for (int i = first; i < last; ++i)
		m_pForeFont->Draw(const_cast<char*>(m_Lines[i].text.c_str()), m_hForeSurf,
			0, (i - first) * pitch, LTF_JUSTIFY_LEFT, kWhite);
	if (pages > 1)
	{
		char hint[64];
		std::snprintf(hint, sizeof(hint), "Page %d/%d - PgUp/PgDn", page + 1, pages);
		m_pForeFont->Draw(hint, m_hForeSurf, m_nTextWidth / 2,
			(last - first) * pitch, LTF_JUSTIFY_CENTER, kWhite);
	}
	m_nPage = page;
	return true;
}

void CPopupText::Clear()
{
	ClearSurfaces();
	m_Lines.clear();
	m_nPage = 0;

	while (m_SFXArray.GetSize() > 0)
	{
		CSpecialFX *pSFX = m_SFXArray[0];
		debug_delete(pSFX);
		m_SFXArray.Remove(0);
	}

	m_bVisible = LTFALSE;

	if (g_pInterfaceMgr)
	{
		g_pGameClientShell->GetWeaponModel()->Disable(LTFALSE);
		g_pInterfaceMgr->EnableCrosshair(LTTRUE);
	}
}

void CPopupText::Draw()
{
	if (!m_bVisible || !m_hForeSurf) return;

	LTSurfaceBlend oldBlend = LTSURFACEBLEND_ALPHA;

	g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_MASK);
	g_pLTClient->DrawSurfaceToSurface(g_pLTClient->GetScreenSurface(), m_hForeSurf, NULL, m_pos.x+1, m_pos.y+1);
	g_pLTClient->SetOptimized2DBlend(LTSURFACEBLEND_ADD);
	g_pLTClient->SetOptimized2DColor(hTextColor);
	g_pLTClient->DrawSurfaceToSurface(g_pLTClient->GetScreenSurface(), m_hForeSurf, NULL, m_pos.x, m_pos.y);
	g_pLTClient->SetOptimized2DColor(kWhite);
	g_pLTClient->SetOptimized2DBlend(oldBlend);
}


void CPopupText::Show(HMESSAGEREAD hMessage)
{
//	g_pLTClient->ClearInput();
    uint32 dwId = g_pLTClient->ReadFromMessageDWord(hMessage);
	ShowText((int)dwId);

    uint8 nSFX = g_pLTClient->ReadFromMessageByte(hMessage);
	int nSFXID = 0;
	char szSFX[128] = "";
	if (!m_bVisible) return;

	HOBJECT hCamera = g_pGameClientShell->GetCamera();
	if (!hCamera) return;
	g_pLTClient->GetObjectPos(hCamera, &g_vPos);
	if (nSFX)
	{
		for (uint8 i = 0; i < nSFX; i++)
		{
			hMessage->ReadStringFL(szSFX, sizeof(szSFX));
			CreateScaleFX(szSFX);
			CScaleFX* pScaleFX = g_pFXButeMgr->GetScaleFX(szSFX);
			nSFXID = pScaleFX->nId;
		}
	}
	else
	{
		CreateScaleFX("DefaultPopup");
	}

	g_pGameClientShell->GetIntelItemMgr()->AddItem(nSFXID,dwId);

}


void CPopupText::CreateScaleFX(char *szFXName)
{
	CBaseScaleFX *pSFX = LTNULL;
	CScaleFX* pScaleFX = g_pFXButeMgr->GetScaleFX(szFXName);
	if (pScaleFX)
	{
		pSFX = debug_new(CBaseScaleFX);
		// This assumes that flag_reallyclose is always used with
		// these fx.
		g_pFXButeMgr->CreateScaleFX(pScaleFX, g_vPos, LTVector(0, 0, 1),
			LTNULL, LTNULL, pSFX);
		m_SFXArray.Add(pSFX);

		if (pScaleFX->eType == SCALEFX_MODEL)
		{
			HOBJECT hObj = pSFX->GetObject();
			if (hObj)
			{
				uint32 dwAni = g_pLTClient->GetAnimIndex(hObj, "Interface");
				if (dwAni != INVALID_ANI)
				{
					g_pLTClient->SetModelAnimation(hObj, dwAni);
				}
			}
		}
	}
}

void CPopupText::Update()
{
	for (uint32 i = 0; i < m_SFXArray.GetSize(); i++)
	{
		m_SFXArray[i]->Update();
	}
}

LTBOOL CPopupText::OnKeyDown(int key, int rep)
{
	if (m_bVisible && (key == VK_PRIOR || key == VK_NEXT))
	{
		const int pages = ((int)m_Lines.size() + m_nLinesPerPage - 1) / m_nLinesPerPage;
		const int next = m_nPage + (key == VK_NEXT ? 1 : -1);
		if (next >= 0 && next < pages) DrawPage(next);
		return LTTRUE;
	}

	// They pressed escape - close the popup
	if (key == VK_ESCAPE)// || key == m_nKey)
	{
		Clear();
        return LTTRUE;
	}
	else if (g_vtPopupAdjust.GetFloat())
	{
		for (uint32 i = 0; i < m_SFXArray.GetSize(); i++)
		{
			if (g_vtPopupAdjust.GetFloat())
			{
				if (g_pLTClient->GetObjectType(m_SFXArray[i]->GetObject()) == OT_MODEL)
				{
					UpdateModelPos(m_SFXArray[i]->GetObject(), key);
				}
			}
		}
	}
	return LTFALSE;
}
