#pragma once

// A small dialog for typing a note against a clip.
// The note is stored separately from the clip, the clip's data and description are not changed.
class CClipNote : public CDialog
{
public:
	CClipNote(CWnd *pParent = NULL);

	enum { IDD = IDD_CLIP_NOTE };

	CString m_csNote;

protected:
	virtual void DoDataExchange(CDataExchange *pDX);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	DECLARE_MESSAGE_MAP()
};
