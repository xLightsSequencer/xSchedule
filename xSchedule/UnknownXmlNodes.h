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

#include <wx/xml/xml.h>

#include <utility>
#include <vector>

// XML elements a loader did not recognise, most likely written by a newer xSchedule (a new kind of playlist
// item, for instance). They are kept as they were read so that saving the show writes them back rather than
// losing them, each one after the same number of recognised elements as it followed when it was loaded.
class UnknownXmlNodes
{
    // how many recognised elements came before the node when it was loaded, and a copy of the node
    std::vector<std::pair<size_t, wxXmlNode*>> _nodes;

    void CopyFrom(const UnknownXmlNodes& other)
    {
        for (const auto& it : other._nodes) {
            _nodes.emplace_back(it.first, new wxXmlNode(*it.second));
        }
    }

public:
    UnknownXmlNodes() = default;
    UnknownXmlNodes(const UnknownXmlNodes& other)
    {
        CopyFrom(other);
    }
    UnknownXmlNodes& operator=(const UnknownXmlNodes& other)
    {
        if (this != &other) {
            Clear();
            CopyFrom(other);
        }
        return *this;
    }
    ~UnknownXmlNodes()
    {
        Clear();
    }

    void Clear()
    {
        for (auto& it : _nodes) {
            delete it.second;
        }
        _nodes.clear();
    }

    // keep a copy of node, which came after knownBefore recognised elements
    void Add(size_t knownBefore, const wxXmlNode* node)
    {
        _nodes.emplace_back(knownBefore, new wxXmlNode(*node));
    }

    bool IsEmpty() const
    {
        return _nodes.empty();
    }
    size_t Count() const
    {
        return _nodes.size();
    }
    const wxXmlNode* Get(size_t index) const
    {
        return index < _nodes.size() ? _nodes[index].second : nullptr;
    }

    // add copies of the kept nodes to parent, whose children are the recognised elements as saved
    void AddTo(wxXmlNode* parent) const
    {
        size_t inserted = 0;
        for (const auto& it : _nodes) {
            // the nodes are in load order, so every one already inserted sits before this one
            size_t target = it.first + inserted;
            wxXmlNode* before = nullptr;
            size_t elements = 0;
            for (wxXmlNode* n = parent->GetChildren(); n != nullptr; n = n->GetNext()) {
                if (n->GetType() != wxXML_ELEMENT_NODE) {
                    continue;
                }
                if (elements == target) {
                    before = n;
                    break;
                }
                ++elements;
            }
            wxXmlNode* copy = new wxXmlNode(*it.second);
            if (before != nullptr) {
                parent->InsertChild(copy, before);
            } else {
                parent->AddChild(copy);
            }
            ++inserted;
        }
    }
};
