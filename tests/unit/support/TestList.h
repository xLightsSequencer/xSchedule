#pragma once

// A list as in a wxChoice, but without a window.

#include <wx/arrstr.h>
#include <wx/ctrlsub.h>
#include <wx/string.h>

#include <string>
#include <vector>

class TestList : public wxItemContainer {
    std::vector<wxString> _items;
    std::vector<void*> _data;
    int _selection = wxNOT_FOUND;

public:
    explicit TestList(const std::vector<std::string>& items = {}) {
        for (const auto& it : items) Append(wxString(it));
        if (!items.empty()) SetSelection(0);
    }
    ~TestList() override { Clear(); }

    unsigned int GetCount() const override { return (unsigned int)_items.size(); }
    wxString GetString(unsigned int n) const override { return _items[n]; }
    void SetString(unsigned int n, const wxString& s) override { _items[n] = s; }
    void SetSelection(int n) override { _selection = n; }
    int GetSelection() const override { return _selection; }

protected:
    int DoInsertItems(const wxArrayStringsAdapter& items, unsigned int pos, void** clientData, wxClientDataType type) override {
        for (unsigned int i = 0; i < items.GetCount(); ++i) {
            _items.insert(_items.begin() + pos + i, items[i]);
            _data.insert(_data.begin() + pos + i, nullptr);
            AssignNewItemClientData(pos + i, clientData, i, type);
        }
        return (int)(pos + items.GetCount()) - 1;
    }
    void DoSetItemClientData(unsigned int n, void* data) override { _data[n] = data; }
    void* DoGetItemClientData(unsigned int n) const override { return _data[n]; }
    void DoClear() override { _items.clear(); _data.clear(); _selection = wxNOT_FOUND; }
    void DoDeleteOneItem(unsigned int n) override { _items.erase(_items.begin() + n); _data.erase(_data.begin() + n); }
};
