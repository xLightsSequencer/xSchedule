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

#include <wx/filefn.h>
#include <wx/filename.h>

#include <cstdlib>
#include <ctime>
#include <string>

// What a show file looked like when it was loaded or saved, to see later whether something else has written to it
class ShowFileStamp {
    std::string _file;
    bool _exists = false;
    time_t _modified = 0;
    wxULongLong _size = 0;

public:
    ShowFileStamp() = default;
    explicit ShowFileStamp(const std::string& file) :
        _file(file), _exists(wxFileExists(file)) {
        if (_exists) {
            _modified = wxFileModificationTime(file);
            _size = wxFileName::GetSize(file);
        }
    }

    // true if there is a file now and it isn't the one that was stamped. A file that has gone is no change: there
    // is nothing in it to lose.
    bool ChangedSince() const {
        const ShowFileStamp now(_file);
        if (!now._exists) return false;
        // a network drive can round the time once the file is closed
        return !_exists || now._size != _size || std::abs((long long)now._modified - (long long)_modified) > 2;
    }
};
