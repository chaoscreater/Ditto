#include "stdafx.h"
#include "cp_main.h"
#include "GroupTabBar.h"
#include <algorithm>

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

// Returns a colour that is percentOfB percent of the way from a to b
static COLORREF BlendColor(COLORREF a, COLORREF b, int percentOfB)
{
	int r = (GetRValue(a) * (100 - percentOfB) + GetRValue(b) * percentOfB) / 100;
	int g = (GetGValue(a) * (100 - percentOfB) + GetGValue(b) * percentOfB) / 100;
	int bl = (GetBValue(a) * (100 - percentOfB) + GetBValue(b) * percentOfB) / 100;
	return RGB(r, g, bl);
}

CGroupTabBar::CGroupTabBar() :
	m_pDpi(NULL),
	m_pFont(NULL),
	m_overflowFrom(0),
	m_rowCount(0),
	m_layoutWidth(-1),
	m_layoutDirty(true),
	m_selectedID(GROUP_TAB_NONE),
	m_hotIndex(HIT_NONE),
	m_pressedIndex(HIT_NONE),
	m_trackingMouse(false),
	m_pressPoint(0, 0),
	m_dragging(false),
	m_dragSlot(-1),
	m_dropIndex(HIT_NONE)
{
	m_overflowRect.SetRectEmpty();
}

CGroupTabBar::~CGroupTabBar()
{
}

BEGIN_MESSAGE_MAP(CGroupTabBar, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_CAPTURECHANGED()
	ON_WM_SETCURSOR()
END_MESSAGE_MAP()

BOOL CGroupTabBar::Create(CWnd *pParent, UINT nID, CDPI *pDpi)
{
	m_pDpi = pDpi;

	CString className = AfxRegisterWndClass(0, ::LoadCursor(NULL, IDC_ARROW), NULL, NULL);

	BOOL created = CWnd::Create(className, _T(""), WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pParent, nID);
	if (created)
	{
		m_dropTarget.m_onOver = [this](CPoint point) { return OnClipDragOver(point); };
		m_dropTarget.m_onLeave = [this]() { ClearDropHighlight(); };
		m_dropTarget.m_onDrop = [this](CPoint point) { return OnClipDrop(point); };
		m_dropTarget.Register(this);
	}

	return created;
}

void CGroupTabBar::SetClipDropHandler(std::function<bool(int)> canDrop, std::function<bool(int)> onDrop)
{
	m_canDropOnTab = canDrop;
	m_onDropOnTab = onDrop;
}

void CGroupTabBar::ClearDropHighlight()
{
	if (m_dropIndex != HIT_NONE)
	{
		m_dropIndex = HIT_NONE;

		if (m_hWnd != NULL)
		{
			Invalidate(FALSE);
			UpdateWindow();
		}
	}
}

// Clips are being dragged over the bar. The tab under the mouse lights up if the clips can be dropped on it.
DROPEFFECT CGroupTabBar::OnClipDragOver(CPoint point)
{
	int hit = HitTest(point);
	int newIndex = HIT_NONE;

	if (hit >= 0 && hit < (int)m_tabs.size() && m_canDropOnTab && m_canDropOnTab(m_tabs[hit].m_id))
	{
		newIndex = hit;
	}

	if (newIndex != m_dropIndex)
	{
		m_dropIndex = newIndex;
		Invalidate(FALSE);
		UpdateWindow();
	}

	return (newIndex != HIT_NONE) ? DROPEFFECT_COPY : DROPEFFECT_NONE;
}

BOOL CGroupTabBar::OnClipDrop(CPoint point)
{
	int hit = HitTest(point);

	if (hit >= 0 && hit < (int)m_tabs.size() && m_canDropOnTab && m_onDropOnTab && m_canDropOnTab(m_tabs[hit].m_id))
	{
		int id = m_tabs[hit].m_id;

		if (m_onDropOnTab(id) == false)
		{
			return FALSE;
		}

		// Clips dropped on the + tab: the parent asks for the new group's name once the drag has finished
		if (id == GROUP_TAB_NEW)
		{
			NotifyNewGroup(true);
		}

		return TRUE;
	}

	return FALSE;
}

void CGroupTabBar::SetTabFont(CFont *pFont)
{
	m_pFont = pFont;
	m_naturalWidths.clear();
	m_layoutDirty = true;

	if (m_hWnd != NULL)
	{
		Invalidate(FALSE);
	}
}

bool CGroupTabBar::SetTabs(const std::vector<CGroupTabItem> &tabs)
{
	// The + tab always goes on the end
	std::vector<CGroupTabItem> withNewTab = tabs;
	withNewTab.push_back(CGroupTabItem(GROUP_TAB_NEW, _T("+")));

	if (withNewTab == m_tabs)
	{
		return false;
	}

	m_tabs = withNewTab;
	m_naturalWidths.clear();
	m_layoutDirty = true;
	m_hotIndex = HIT_NONE;
	m_pressedIndex = HIT_NONE;
	m_dragging = false;
	m_dragSlot = -1;
	m_dropIndex = HIT_NONE;

	if (m_hWnd != NULL)
	{
		Invalidate(FALSE);
	}

	return true;
}

std::vector<int> CGroupTabBar::GetTabIDs() const
{
	std::vector<int> ids;
	for (size_t i = 0; i < m_tabs.size(); i++)
	{
		if (m_tabs[i].m_id != GROUP_TAB_NEW)
		{
			ids.push_back(m_tabs[i].m_id);
		}
	}

	return ids;
}

void CGroupTabBar::SetSelectedID(int id)
{
	if (m_selectedID == id)
	{
		return;
	}

	m_selectedID = id;

	if (m_hWnd != NULL)
	{
		Invalidate(FALSE);
	}
}

CFont *CGroupTabBar::GetDrawFont()
{
	if (m_pFont != NULL && m_pFont->GetSafeHandle() != NULL)
	{
		return m_pFont;
	}

	return CFont::FromHandle((HFONT)::GetStockObject(DEFAULT_GUI_FONT));
}

void CGroupTabBar::RebuildNaturalWidths()
{
	m_naturalWidths.clear();
	m_layoutDirty = true;

	if (m_hWnd == NULL)
	{
		return;
	}

	const int padding = Scale(12);
	const int minWidth = Scale(44);
	const int maxWidth = Scale(180);
	// The + tab is narrower than the group tabs
	const int newTabWidth = Scale(32);

	CClientDC dc(this);
	CFont *pOldFont = dc.SelectObject(GetDrawFont());

	for (size_t i = 0; i < m_tabs.size(); i++)
	{
		CSize size = dc.GetTextExtent(m_tabs[i].m_text);

		int width = size.cx + padding * 2;
		// Brackets stop the Windows min/max macros getting in the way
		width = (std::max)(width, IsNewGroupTab((int)i) ? newTabWidth : minWidth);
		width = (std::min)(width, maxWidth);

		m_naturalWidths.push_back(width);
	}

	dc.SelectObject(pOldFont);
}

// Makes the tabs from first up to (not including) last fill the whole row
void CGroupTabBar::SpreadRow(int first, int last, int rowWidth)
{
	if (last <= first)
	{
		return;
	}

	int extra = rowWidth - m_rects[last - 1].right;
	if (extra <= 0)
	{
		return;
	}

	int count = last - first;
	int addToEach = extra / count;
	int remainder = extra % count;

	int x = 0;
	for (int i = first; i < last; i++)
	{
		int width = m_rects[i].Width() + addToEach;
		if (i == last - 1)
		{
			width += remainder;
		}

		m_rects[i].left = x;
		m_rects[i].right = x + width;
		x += width;
	}
}

void CGroupTabBar::Layout(int width)
{
	if (m_naturalWidths.size() != m_tabs.size())
	{
		RebuildNaturalWidths();
	}

	if (m_layoutDirty == false && width == m_layoutWidth)
	{
		return;
	}

	m_layoutWidth = width;
	m_layoutDirty = false;

	const int count = (int)m_tabs.size();

	m_rects.assign(count, CRect(0, 0, 0, 0));
	m_overflowFrom = count;
	m_overflowRect.SetRectEmpty();
	m_rowCount = count > 0 ? 1 : 0;

	if (count == 0 || width <= 0 || (int)m_naturalWidths.size() != count)
	{
		return;
	}

	const int rowHeight = RowHeight();
	const int overflowWidth = Scale(28);

	// Pass 0 tries to fit everything. If something does not fit, pass 1 lays the tabs out again,
	// leaving room on the last row for the drop down button.
	for (int pass = 0; pass < 2; pass++)
	{
		const bool reserveOverflowButton = (pass == 1);

		auto rowWidthFor = [&](int row)
		{
			return (reserveOverflowButton && row == MAX_ROWS - 1) ? width - overflowWidth : width;
		};

		for (int i = 0; i < count; i++)
		{
			m_rects[i].SetRectEmpty();
		}

		m_overflowFrom = count;
		m_rowCount = 1;

		int row = 0;
		int x = 0;
		int rowStart = 0;

		for (int i = 0; i < count; i++)
		{
			int tabWidth = (std::min)(m_naturalWidths[i], rowWidthFor(row));

			if (x > 0 && x + tabWidth > rowWidthFor(row))
			{
				// This row is full, spread its tabs across the whole row and start a new row
				SpreadRow(rowStart, i, rowWidthFor(row));

				row++;
				x = 0;
				rowStart = i;
				tabWidth = (std::min)(m_naturalWidths[i], rowWidthFor(row));
			}

			if (row >= MAX_ROWS)
			{
				m_overflowFrom = i;
				break;
			}

			m_rects[i] = CRect(x, row * rowHeight, x + tabWidth, (row + 1) * rowHeight);
			x += tabWidth;
			m_rowCount = row + 1;
		}

		if (m_overflowFrom == count)
		{
			break;
		}

		if (pass == 1)
		{
			m_overflowRect = CRect(width - overflowWidth, (MAX_ROWS - 1) * rowHeight, width, MAX_ROWS * rowHeight);
			m_rowCount = MAX_ROWS;
		}
	}
}

int CGroupTabBar::CalcHeight(int width)
{
	Layout(width);

	return m_rowCount * RowHeight();
}

int CGroupTabBar::HitTest(CPoint point) const
{
	for (size_t i = 0; i < m_rects.size(); i++)
	{
		if (m_rects[i].IsRectEmpty() == FALSE && m_rects[i].PtInRect(point))
		{
			return (int)i;
		}
	}

	if (m_overflowRect.IsRectEmpty() == FALSE && m_overflowRect.PtInRect(point))
	{
		return HIT_OVERFLOW;
	}

	return HIT_NONE;
}

void CGroupTabBar::NotifySelected(int id)
{
	CWnd *pParent = GetParent();
	if (pParent != NULL)
	{
		// Post so the tabs can be rebuilt without us still being in the middle of a mouse message
		pParent->PostMessage(NM_GROUP_TAB_SELECTED, (WPARAM)id, 0);
	}
}

void CGroupTabBar::NotifyOrderChanged()
{
	CWnd *pParent = GetParent();
	if (pParent != NULL)
	{
		pParent->PostMessage(NM_GROUP_TAB_ORDER_CHANGED, 0, 0);
	}
}

void CGroupTabBar::NotifyNewGroup(bool clipsDropped)
{
	CWnd *pParent = GetParent();
	if (pParent != NULL)
	{
		// Posted so the new group's name is asked for after the click or the drag and drop has finished
		pParent->PostMessage(NM_GROUP_TAB_NEW_GROUP, clipsDropped ? 1 : 0, 0);
	}
}

int CGroupTabBar::CalcDropSlot(CPoint point) const
{
	int hit = HitTest(point);
	int slot = -1;

	if (hit == 0)
	{
		// Over History, which always stays first: drop straight after it
		slot = 1;
	}
	else if (hit > 0)
	{
		// Left half of a tab drops before it, right half drops after it
		slot = (point.x < m_rects[hit].CenterPoint().x) ? hit : hit + 1;
	}
	else if (hit == HIT_NONE)
	{
		// Past the last tab on a row that is not full: drop after that tab
		int last = -1;
		for (int i = 0; i < m_overflowFrom && i < (int)m_rects.size(); i++)
		{
			if (m_rects[i].top <= point.y && point.y < m_rects[i].bottom)
			{
				last = i;
			}
		}

		if (last >= 0 && point.x >= m_rects[last].right)
		{
			slot = last + 1;
		}
	}

	// The + tab always stays last, so nothing can be dropped after it
	if (slot > NewGroupTabIndex())
	{
		slot = NewGroupTabIndex();
	}

	return slot;
}

// Moves the tab at from into the gap slot (a gap number from CalcDropSlot). Returns false if nothing moved.
bool CGroupTabBar::MoveTab(int from, int slot)
{
	// History (index 0) never moves and nothing can go before it.
	// The + tab never moves and nothing can go after it.
	if (from < 1 || from >= NewGroupTabIndex() || slot < 1 || slot > NewGroupTabIndex())
	{
		return false;
	}

	int to = (slot > from) ? slot - 1 : slot;
	if (to == from)
	{
		return false;
	}

	CGroupTabItem item = m_tabs[from];
	m_tabs.erase(m_tabs.begin() + from);
	m_tabs.insert(m_tabs.begin() + to, item);

	m_naturalWidths.clear();
	m_layoutDirty = true;

	return true;
}

void CGroupTabBar::ShowOverflowMenu()
{
	CMenu menu;
	if (menu.CreatePopupMenu() == FALSE)
	{
		return;
	}

	for (int i = m_overflowFrom; i < (int)m_tabs.size(); i++)
	{
		if (IsNewGroupTab(i))
		{
			// The + tab did not fit either, so it is a menu item at the bottom
			if (i > m_overflowFrom)
			{
				menu.AppendMenu(MF_SEPARATOR);
			}

			menu.AppendMenu(MF_STRING, i + 1, theApp.m_Language.GetString(_T("GroupTabNewGroup"), _T("New Group...")));
			continue;
		}

		CString text = m_tabs[i].m_text;
		text.Replace(_T("&"), _T("&&"));

		UINT flags = MF_STRING;
		if (m_tabs[i].m_id == m_selectedID)
		{
			flags |= MF_CHECKED;
		}

		menu.AppendMenu(flags, i + 1, text);
	}

	CPoint point(m_overflowRect.right, m_overflowRect.bottom);
	ClientToScreen(&point);

	int cmd = menu.TrackPopupMenu(TPM_RIGHTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY, point.x, point.y, this);
	if (cmd > 0 && cmd <= (int)m_tabs.size())
	{
		if (IsNewGroupTab(cmd - 1))
		{
			NotifyNewGroup(false);
		}
		else
		{
			NotifySelected(m_tabs[cmd - 1].m_id);
		}
	}
}

BOOL CGroupTabBar::OnEraseBkgnd(CDC *pDC)
{
	return TRUE;
}

void CGroupTabBar::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);

	Layout(cx);
	Invalidate(FALSE);
}

void CGroupTabBar::OnPaint()
{
	CPaintDC dc(this);

	CRect client;
	GetClientRect(&client);
	if (client.IsRectEmpty())
	{
		return;
	}

	Layout(client.Width());

	CDC memDC;
	memDC.CreateCompatibleDC(&dc);

	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&dc, client.Width(), client.Height());
	CBitmap *pOldBitmap = memDC.SelectObject(&bitmap);

	const COLORREF barBg = CGetSetOptions::m_Theme.MainWindowBG();
	const COLORREF textColor = CGetSetOptions::m_Theme.ListBoxEvenRowsText();
	const COLORREF selectedBg = CGetSetOptions::m_Theme.ListBoxSelectedBG();
	const COLORREF selectedText = CGetSetOptions::m_Theme.ListBoxSelectedText();
	const COLORREF idleBg = BlendColor(barBg, textColor, 12);
	const COLORREF hotBg = BlendColor(barBg, selectedBg, 45);

	memDC.FillSolidRect(client, barBg);

	CFont *pOldFont = memDC.SelectObject(GetDrawFont());
	memDC.SetBkMode(TRANSPARENT);

	const int textPadding = Scale(6);

	for (int i = 0; i < (int)m_tabs.size() && i < (int)m_rects.size(); i++)
	{
		if (m_rects[i].IsRectEmpty())
		{
			continue;
		}

		CRect tabRect = m_rects[i];
		tabRect.DeflateRect(1, 1);

		bool selected = (m_tabs[i].m_id == m_selectedID);
		bool hot = (i == m_hotIndex);

		if (i == m_dropIndex)
		{
			// Clips are being dragged over this tab and can be dropped on it
			memDC.FillSolidRect(tabRect, selectedBg);
			memDC.SetTextColor(selectedText);
		}
		else if (m_dragging && i == m_pressedIndex)
		{
			// The tab being dragged is drawn faded so it is clear it is being moved
			memDC.FillSolidRect(tabRect, BlendColor(barBg, idleBg, 50));
			memDC.SetTextColor(BlendColor(barBg, textColor, 50));
		}
		else
		{
			memDC.FillSolidRect(tabRect, selected ? selectedBg : (hot ? hotBg : idleBg));
			memDC.SetTextColor(selected ? selectedText : textColor);
		}

		CRect textRect = tabRect;
		textRect.DeflateRect(textPadding, 0);
		memDC.DrawText(m_tabs[i].m_text, textRect, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
	}

	if (m_overflowRect.IsRectEmpty() == FALSE)
	{
		bool selectedHidden = false;
		for (int i = m_overflowFrom; i < (int)m_tabs.size(); i++)
		{
			if (m_tabs[i].m_id == m_selectedID)
			{
				selectedHidden = true;
				break;
			}
		}

		CRect buttonRect = m_overflowRect;
		buttonRect.DeflateRect(1, 1);

		bool hot = (m_hotIndex == HIT_OVERFLOW);
		memDC.FillSolidRect(buttonRect, selectedHidden ? selectedBg : (hot ? hotBg : idleBg));

		// Small down pointing triangle
		COLORREF arrowColor = selectedHidden ? selectedText : textColor;
		int arrowWidth = Scale(8);
		int arrowHeight = Scale(4);
		CPoint center = buttonRect.CenterPoint();

		POINT points[3] = {
			{ center.x - arrowWidth / 2, center.y - arrowHeight / 2 },
			{ center.x + arrowWidth / 2, center.y - arrowHeight / 2 },
			{ center.x, center.y + arrowHeight / 2 + 1 }
		};

		CBrush brush(arrowColor);
		CPen pen(PS_SOLID, 1, arrowColor);
		CBrush *pOldBrush = memDC.SelectObject(&brush);
		CPen *pOldPen = memDC.SelectObject(&pen);
		memDC.Polygon(points, 3);
		memDC.SelectObject(pOldPen);
		memDC.SelectObject(pOldBrush);
	}

	// While dragging, a vertical line shows where the tab will land
	if (m_dragging && m_dragSlot >= 1 && m_dragSlot != m_pressedIndex && m_dragSlot != m_pressedIndex + 1)
	{
		CRect lineRect;
		bool haveLine = false;

		if (m_dragSlot < m_overflowFrom && m_dragSlot < (int)m_rects.size() && m_rects[m_dragSlot].IsRectEmpty() == FALSE)
		{
			lineRect = m_rects[m_dragSlot];
			lineRect.right = lineRect.left;
			haveLine = true;
		}
		else if (m_dragSlot - 1 < (int)m_rects.size() && m_rects[m_dragSlot - 1].IsRectEmpty() == FALSE)
		{
			lineRect = m_rects[m_dragSlot - 1];
			lineRect.left = lineRect.right;
			haveLine = true;
		}

		if (haveLine)
		{
			int lineWidth = Scale(3);
			lineRect.top += 2;
			lineRect.bottom -= 2;
			lineRect.left -= lineWidth / 2;
			lineRect.right = lineRect.left + lineWidth;

			memDC.FillSolidRect(lineRect, textColor);
		}
	}

	memDC.SelectObject(pOldFont);

	dc.BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);

	memDC.SelectObject(pOldBitmap);
}

void CGroupTabBar::OnMouseMove(UINT nFlags, CPoint point)
{
	// Start dragging once the mouse has moved a little with the button held down on a group tab
	if (m_dragging == false &&
		m_pressedIndex > 0 &&
		IsNewGroupTab(m_pressedIndex) == false &&
		GetCapture() == this &&
		(nFlags & MK_LBUTTON))
	{
		if (abs(point.x - m_pressPoint.x) >= ::GetSystemMetrics(SM_CXDRAG) ||
			abs(point.y - m_pressPoint.y) >= ::GetSystemMetrics(SM_CYDRAG))
		{
			m_dragging = true;
			m_dragSlot = m_pressedIndex;
			m_hotIndex = HIT_NONE;
			Invalidate(FALSE);
		}
	}

	if (m_dragging)
	{
		int slot = CalcDropSlot(point);
		if (slot >= 1 && slot != m_dragSlot)
		{
			m_dragSlot = slot;
			Invalidate(FALSE);
		}

		CWnd::OnMouseMove(nFlags, point);
		return;
	}

	int hit = HitTest(point);
	if (hit != m_hotIndex)
	{
		m_hotIndex = hit;
		Invalidate(FALSE);
	}

	if (m_trackingMouse == false)
	{
		TRACKMOUSEEVENT track = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, m_hWnd, 0 };
		if (::TrackMouseEvent(&track))
		{
			m_trackingMouse = true;
		}
	}

	CWnd::OnMouseMove(nFlags, point);
}

void CGroupTabBar::OnMouseLeave()
{
	m_trackingMouse = false;

	if (m_hotIndex != HIT_NONE)
	{
		m_hotIndex = HIT_NONE;
		Invalidate(FALSE);
	}
}

BOOL CGroupTabBar::OnSetCursor(CWnd *pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest == HTCLIENT && m_dragging)
	{
		::SetCursor(::LoadCursor(NULL, IDC_SIZEALL));
		return TRUE;
	}

	if (nHitTest == HTCLIENT)
	{
		CPoint point;
		::GetCursorPos(&point);
		ScreenToClient(&point);

		if (HitTest(point) != HIT_NONE)
		{
			::SetCursor(::LoadCursor(NULL, IDC_HAND));
			return TRUE;
		}
	}

	return CWnd::OnSetCursor(pWnd, nHitTest, message);
}

void CGroupTabBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	m_pressedIndex = HitTest(point);
	m_pressPoint = point;
	m_dragging = false;
	m_dragSlot = -1;

	if (m_pressedIndex != HIT_NONE)
	{
		SetCapture();
	}

	CWnd::OnLButtonDown(nFlags, point);
}

// If something else takes the mouse while a tab is being dragged, the drag is cancelled and the tab stays where it was
void CGroupTabBar::OnCaptureChanged(CWnd *pWnd)
{
	if (m_dragging)
	{
		m_dragging = false;
		m_dragSlot = -1;
		m_pressedIndex = HIT_NONE;
		Invalidate(FALSE);
	}

	CWnd::OnCaptureChanged(pWnd);
}

void CGroupTabBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	int pressed = m_pressedIndex;
	bool wasDragging = m_dragging;
	int dragSlot = m_dragSlot;

	// Clear the drag state first so releasing the mouse capture below does not count as a cancelled drag
	m_pressedIndex = HIT_NONE;
	m_dragging = false;
	m_dragSlot = -1;

	if (GetCapture() == this)
	{
		::ReleaseCapture();
	}

	if (wasDragging)
	{
		// The tab was dragged, so this is a move and not a click
		m_hotIndex = HIT_NONE;

		if (MoveTab(pressed, dragSlot))
		{
			NotifyOrderChanged();
		}

		Invalidate(FALSE);

		CWnd::OnLButtonUp(nFlags, point);
		return;
	}

	int hit = HitTest(point);
	if (pressed != HIT_NONE && hit == pressed)
	{
		if (hit == HIT_OVERFLOW)
		{
			ShowOverflowMenu();
		}
		else if (IsNewGroupTab(hit))
		{
			NotifyNewGroup(false);
		}
		else if (hit >= 0 && hit < (int)m_tabs.size())
		{
			NotifySelected(m_tabs[hit].m_id);
		}
	}

	CWnd::OnLButtonUp(nFlags, point);
}
