#pragma once

/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

//(*Headers(RestoreBackupDialog)
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
//*)

#include "ShowBackups.h"

#include <string>
#include <vector>

// File > Restore from Backup: the show file's backups, newest first, to pick one to put back
class RestoreBackupDialog: public wxDialog
{
    std::string _showDir;
    std::vector<ShowBackups::Backup> _backups;
    std::string _chosen;
    std::string _chosenWhen;

    void ValidateWindow();
    void Choose();

	public:

		RestoreBackupDialog(wxWindow* parent, const std::string& showDir, const std::string& showFile, wxWindowID id=wxID_ANY,const wxPoint& pos=wxDefaultPosition,const wxSize& size=wxDefaultSize);
		virtual ~RestoreBackupDialog();

		// the chosen backup file, and when it was taken as the list shows it
		const std::string& GetChosen() const { return _chosen; }
		const std::string& GetChosenWhen() const { return _chosenWhen; }

		//(*Declarations(RestoreBackupDialog)
		wxButton* Button_Close;
		wxButton* Button_OpenFolder;
		wxButton* Button_Restore;
		wxListView* ListView_Backups;
		wxStaticText* StaticText_Intro;
		//*)

	protected:

		//(*Identifiers(RestoreBackupDialog)
		static const wxWindowID ID_STATICTEXT1;
		static const wxWindowID ID_LISTVIEW1;
		static const wxWindowID ID_BUTTON1;
		static const wxWindowID ID_BUTTON2;
		//*)

	private:

		//(*Handlers(RestoreBackupDialog)
		void OnListView_BackupsItemSelect(wxListEvent& event);
		void OnListView_BackupsItemDeselect(wxListEvent& event);
		void OnListView_BackupsItemActivated(wxListEvent& event);
		void OnButton_OpenFolderClick(wxCommandEvent& event);
		void OnButton_RestoreClick(wxCommandEvent& event);
		//*)

		DECLARE_EVENT_TABLE()
};
