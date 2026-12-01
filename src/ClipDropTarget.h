#pragma once

#include <functional>

// A drop target that hands the work to functions set by the window that owns it.
// Used so clips that are being dragged out of the Ditto list can be dropped on a group
// (a group tab or a group row in the list). The points given to the functions are in
// client coordinates of the window the target was registered with.
class CClipDropTarget : public COleDropTarget
{
public:
	// Called while something is dragged over the window. Return DROPEFFECT_COPY to allow a drop here, DROPEFFECT_NONE if not
	std::function<DROPEFFECT(CPoint)> m_onOver;

	// Called when the drag moves off the window, or ends
	std::function<void()> m_onLeave;

	// Called when the mouse button is let go over the window. Return TRUE if the drop was handled
	std::function<BOOL(CPoint)> m_onDrop;

	virtual DROPEFFECT OnDragEnter(CWnd *pWnd, COleDataObject *pDataObject, DWORD dwKeyState, CPoint point)
	{
		return OnDragOver(pWnd, pDataObject, dwKeyState, point);
	}

	virtual DROPEFFECT OnDragOver(CWnd *pWnd, COleDataObject *pDataObject, DWORD dwKeyState, CPoint point)
	{
		if (m_onOver)
		{
			return m_onOver(point);
		}

		return DROPEFFECT_NONE;
	}

	virtual void OnDragLeave(CWnd *pWnd)
	{
		if (m_onLeave)
		{
			m_onLeave();
		}
	}

	virtual BOOL OnDrop(CWnd *pWnd, COleDataObject *pDataObject, DROPEFFECT dropEffect, CPoint point)
	{
		BOOL handled = FALSE;

		if (m_onDrop)
		{
			handled = m_onDrop(point);
		}

		if (m_onLeave)
		{
			m_onLeave();
		}

		return handled;
	}
};
