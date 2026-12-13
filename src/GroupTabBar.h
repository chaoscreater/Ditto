#pragma once

#include <vector>
#include <functional>
#include "DPI.h"
#include "ClipDropTarget.h"

// Posted to the parent window when the user clicks a tab.
// wParam = group id (-1 = History, the list with no group)
#define NM_GROUP_TAB_SELECTED	(WM_USER + 0x132)

// Posted to the parent window after the user drags a tab to a new position.
// Call GetTabIDs() to read the new order.
#define NM_GROUP_TAB_ORDER_CHANGED	(WM_USER + 0x134)

// Posted to the parent window when the user clicks the + tab, or drops clips on it.
// wParam = 1 if clips were dropped on it (see SetClipDropHandler), otherwise 0
#define NM_GROUP_TAB_NEW_GROUP	(WM_USER + 0x135)

// Pass to SetSelectedID when no tab should look selected (e.g. while showing starred clips)
#define GROUP_TAB_NONE			-2

// The id of the + tab at the end of the bar, which makes a new group.
// It is also passed to the clip drop handler when clips are dragged over the + tab.
#define GROUP_TAB_NEW			-3

class CGroupTabItem
{
public:
	CGroupTabItem() : m_id(-1) {}
	CGroupTabItem(int id, const CString &text) : m_id(id), m_text(text) {}

	bool operator==(const CGroupTabItem &other) const { return m_id == other.m_id && m_text == other.m_text; }

	int m_id;
	CString m_text;
};

// A row of clickable tabs, one per group, drawn with the current Ditto theme.
// If the tabs do not fit on one row they wrap onto more rows (up to MAX_ROWS).
// Tabs that still do not fit are listed in a drop down menu on the last row.
// Tabs can be dragged to change their order. The first tab (History) stays where it is.
// The last tab is always a small + tab that makes a new group. It also stays where it is.
// Clips dragged out of the Ditto list can be dropped on a tab to move them into that group,
// or on the + tab to make a new group for them.
class CGroupTabBar : public CWnd
{
public:
	CGroupTabBar();
	virtual ~CGroupTabBar();

	BOOL Create(CWnd *pParent, UINT nID, CDPI *pDpi);

	void SetTabFont(CFont *pFont);

	// History and the groups. The + tab is added on the end automatically.
	// Returns true if the tabs are different to the ones already shown
	bool SetTabs(const std::vector<CGroupTabItem> &tabs);
	void SetSelectedID(int id);

	int GetSelectedID() const { return m_selectedID; }

	// History and the groups, not counting the + tab
	int GetTabCount() const { return (int)m_tabs.size() - (HasNewGroupTab() ? 1 : 0); }

	// The ids of History and the groups in the order they are shown (not the + tab)
	std::vector<int> GetTabIDs() const;

	// canDrop(groupId) says whether the clips being dragged can be dropped on that group's tab.
	// onDrop(groupId) is called when they are dropped, it returns true if it moved them.
	void SetClipDropHandler(std::function<bool(int)> canDrop, std::function<bool(int)> onDrop);

	// Height in pixels needed to show all the tabs when the bar is the given width
	int CalcHeight(int width);

protected:
	static const int MAX_ROWS = 3;
	static const int HIT_NONE = -1;
	static const int HIT_OVERFLOW = -2;

	int Scale(int x) const { return m_pDpi != NULL ? m_pDpi->Scale(x) : x; }
	int RowHeight() const { return Scale(26); }

	bool HasNewGroupTab() const { return m_tabs.empty() == false && m_tabs.back().m_id == GROUP_TAB_NEW; }
	bool IsNewGroupTab(int index) const { return index >= 0 && index < (int)m_tabs.size() && m_tabs[index].m_id == GROUP_TAB_NEW; }
	// Index of the + tab, or the tab count if there is no + tab. Group tabs can only be moved in front of it.
	int NewGroupTabIndex() const { return HasNewGroupTab() ? (int)m_tabs.size() - 1 : (int)m_tabs.size(); }
	void NotifyNewGroup(bool clipsDropped);

	void RebuildNaturalWidths();
	void Layout(int width);
	void SpreadRow(int first, int last, int rowWidth);
	int HitTest(CPoint point) const;
	void ShowOverflowMenu();
	void NotifySelected(int id);
	CFont *GetDrawFont();

	// Which gap a dragged tab would drop into (1 = straight after History), or -1 if the cursor is not over the tabs
	int CalcDropSlot(CPoint point) const;
	bool MoveTab(int from, int slot);
	void NotifyOrderChanged();

	DROPEFFECT OnClipDragOver(CPoint point);
	BOOL OnClipDrop(CPoint point);
	void ClearDropHighlight();

	CDPI *m_pDpi;
	CFont *m_pFont;

	std::vector<CGroupTabItem> m_tabs;
	std::vector<int> m_naturalWidths;
	std::vector<CRect> m_rects;
	int m_overflowFrom;
	CRect m_overflowRect;
	int m_rowCount;
	int m_layoutWidth;
	bool m_layoutDirty;

	int m_selectedID;
	int m_hotIndex;
	int m_pressedIndex;
	bool m_trackingMouse;

	// Drag and drop reordering
	CPoint m_pressPoint;
	bool m_dragging;
	int m_dragSlot;

	// Dropping clips onto a tab
	CClipDropTarget m_dropTarget;
	std::function<bool(int)> m_canDropOnTab;
	std::function<bool(int)> m_onDropOnTab;
	int m_dropIndex;

protected:
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC *pDC);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg void OnCaptureChanged(CWnd *pWnd);
	afx_msg BOOL OnSetCursor(CWnd *pWnd, UINT nHitTest, UINT message);
	DECLARE_MESSAGE_MAP()
};
