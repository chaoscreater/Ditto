#include "stdafx.h"
#include "cp_main.h"
#include "ClipNote.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

CClipNote::CClipNote(CWnd *pParent /*=NULL*/)
	: CDialog(CClipNote::IDD, pParent)
{
}

void CClipNote::DoDataExchange(CDataExchange *pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_NOTE_TEXT, m_csNote);
}

BEGIN_MESSAGE_MAP(CClipNote, CDialog)
END_MESSAGE_MAP()

BOOL CClipNote::OnInitDialog()
{
	CDialog::OnInitDialog();

	CEdit *pEdit = (CEdit *)GetDlgItem(IDC_NOTE_TEXT);
	if (pEdit != NULL)
	{
		pEdit->SetFocus();

		//put the cursor at the end of any existing note
		int length = pEdit->GetWindowTextLength();
		pEdit->SetSel(length, length);
	}

	//we set the focus ourselves
	return FALSE;
}

void CClipNote::OnOK()
{
	UpdateData(TRUE);

	m_csNote.Trim();

	CDialog::OnOK();
}
