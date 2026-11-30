/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

//(*InternalHeaders(RestoreBackupDialog)
#include <wx/intl.h>
#include <wx/string.h>
//*)

#include "RestoreBackupDialog.h"

#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/utils.h>

#include <algorithm>

//(*IdInit(RestoreBackupDialog)
const wxWindowID RestoreBackupDialog::ID_STATICTEXT1 = wxNewId();
const wxWindowID RestoreBackupDialog::ID_LISTVIEW1 = wxNewId();
const wxWindowID RestoreBackupDialog::ID_BUTTON1 = wxNewId();
const wxWindowID RestoreBackupDialog::ID_BUTTON2 = wxNewId();
//*)

BEGIN_EVENT_TABLE(RestoreBackupDialog,wxDialog)
	//(*EventTable(RestoreBackupDialog)
	//*)
END_EVENT_TABLE()

RestoreBackupDialog::RestoreBackupDialog(wxWindow* parent, const std::string& showDir, const std::string& showFile, wxWindowID id, const wxPoint& pos, const wxSize& size) :
    _showDir(showDir)
{
	//(*Initialize(RestoreBackupDialog)
	wxBoxSizer* BoxSizer1;
	wxFlexGridSizer* FlexGridSizer1;

	Create(parent, id, _("Restore from Backup"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER, _T("id"));
	SetClientSize(wxDefaultSize);
	Move(wxDefaultPosition);
	FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
	FlexGridSizer1->AddGrowableCol(0);
	FlexGridSizer1->AddGrowableRow(1);
	StaticText_Intro = new wxStaticText(this, ID_STATICTEXT1, _("The show as it was before each save, newest first. Restoring a backup keeps a copy of the current show first."), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	FlexGridSizer1->Add(StaticText_Intro, 1, wxALL|wxEXPAND, 5);
	ListView_Backups = new wxListView(this, ID_LISTVIEW1, wxDefaultPosition, wxDLG_UNIT(this,wxSize(350,180)), wxLC_REPORT|wxLC_SINGLE_SEL, wxDefaultValidator, _T("ID_LISTVIEW1"));
	FlexGridSizer1->Add(ListView_Backups, 1, wxALL|wxEXPAND, 5);
	BoxSizer1 = new wxBoxSizer(wxHORIZONTAL);
	Button_OpenFolder = new wxButton(this, ID_BUTTON1, _("Open Backup Folder"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON1"));
	BoxSizer1->Add(Button_OpenFolder, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Restore = new wxButton(this, ID_BUTTON2, _("Restore"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON2"));
	Button_Restore->SetDefault();
	BoxSizer1->Add(Button_Restore, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Close = new wxButton(this, wxID_CANCEL, _("Close"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("wxID_CANCEL"));
	BoxSizer1->Add(Button_Close, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(BoxSizer1, 0, wxALL|wxEXPAND, 5);
	SetSizer(FlexGridSizer1);
	FlexGridSizer1->Fit(this);
	FlexGridSizer1->SetSizeHints(this);

	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_SELECTED,(wxObjectEventFunction)&RestoreBackupDialog::OnListView_BackupsItemSelect);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_DESELECTED,(wxObjectEventFunction)&RestoreBackupDialog::OnListView_BackupsItemDeselect);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_ACTIVATED,(wxObjectEventFunction)&RestoreBackupDialog::OnListView_BackupsItemActivated);
	Connect(ID_BUTTON1,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&RestoreBackupDialog::OnButton_OpenFolderClick);
	Connect(ID_BUTTON2,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&RestoreBackupDialog::OnButton_RestoreClick);
	//*)

    _backups = ShowBackups::List(showDir, showFile);
    if (_backups.empty()) {
        StaticText_Intro->SetLabel("There are no backups yet. One is kept each time the show is saved.");
    }
    StaticText_Intro->Wrap(ListView_Backups->GetSize().GetWidth());

    ListView_Backups->AppendColumn("Saved");
    ListView_Backups->AppendColumn("Playlists", wxLIST_FORMAT_RIGHT);
    ListView_Backups->AppendColumn("Schedules", wxLIST_FORMAT_RIGHT);
    ListView_Backups->AppendColumn("Size", wxLIST_FORMAT_RIGHT);
    for (const auto& b : _backups) {
        int playlists = 0;
        int schedules = 0;
        const bool ok = ShowBackups::CountContents(b.file, playlists, schedules);
        const wxString when = b.when.Format("%a, ") + b.when.FormatDate() + "  " + b.when.FormatTime();
        const long i = ListView_Backups->InsertItem(ListView_Backups->GetItemCount(), when);
        ListView_Backups->SetItem(i, 1, ok ? wxString::Format("%d", playlists) : wxString("?"));
        ListView_Backups->SetItem(i, 2, ok ? wxString::Format("%d", schedules) : wxString("?"));
        ListView_Backups->SetItem(i, 3, wxFileName::GetHumanReadableSize(wxULongLong(b.size)));
    }
    for (int c = 0; c < ListView_Backups->GetColumnCount(); ++c) {
        ListView_Backups->SetColumnWidth(c, wxLIST_AUTOSIZE_USEHEADER);
        if (!_backups.empty()) {
            const int header = ListView_Backups->GetColumnWidth(c);
            ListView_Backups->SetColumnWidth(c, wxLIST_AUTOSIZE);
            ListView_Backups->SetColumnWidth(c, std::max(header, ListView_Backups->GetColumnWidth(c) + FromDIP(8)));
        }
    }

    Layout();
    Fit();
    if (!_backups.empty()) ListView_Backups->SetFocus();
    ValidateWindow();
}

RestoreBackupDialog::~RestoreBackupDialog()
{
	//(*Destroy(RestoreBackupDialog)
	//*)
}

void RestoreBackupDialog::ValidateWindow()
{
    Button_Restore->Enable(ListView_Backups->GetFirstSelected() >= 0);
    Button_OpenFolder->Enable(wxDir::Exists(ShowBackups::Folder(_showDir)));
}

void RestoreBackupDialog::Choose()
{
    const long i = ListView_Backups->GetFirstSelected();
    if (i < 0 || i >= (long)_backups.size()) return;
    _chosen = _backups[i].file;
    _chosenWhen = ListView_Backups->GetItemText(i).ToStdString();
    EndDialog(wxID_OK);
}

void RestoreBackupDialog::OnListView_BackupsItemSelect(wxListEvent& event)
{
    ValidateWindow();
}

void RestoreBackupDialog::OnListView_BackupsItemDeselect(wxListEvent& event)
{
    ValidateWindow();
}

void RestoreBackupDialog::OnListView_BackupsItemActivated(wxListEvent& event)
{
    Choose();
}

void RestoreBackupDialog::OnButton_OpenFolderClick(wxCommandEvent& event)
{
    wxLaunchDefaultApplication(wxString(ShowBackups::Folder(_showDir)));
}

void RestoreBackupDialog::OnButton_RestoreClick(wxCommandEvent& event)
{
    Choose();
}
