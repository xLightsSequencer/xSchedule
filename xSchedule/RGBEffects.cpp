#include "RGBEffects.h"

#include "../xlights/src-core/utils/ExternalHooks.h"
#include "xScheduleApp.h"
#include "xScheduleMain.h"

#include <log.h>
#include <wx/log.h>

RGBEffects::RGBEffects() {
    std::string showDir = wxGetApp().GetFrame()->GetShowDir();

    _rgbEffects = new wxXmlDocument();
    std::string file = showDir + "/xlights_rgbeffects.xml";
    // a show folder without an xLights layout leaves the document empty (no root)
    if (FileExists(file)) {
        // report a damaged layout in the log rather than a message box every time a matrix is set up
        wxLogNull noLog;
        if (!_rgbEffects->Load(file)) {
            spdlog::warn("Unable to load {}.", file);
        }
    }
}

std::list<std::string> RGBEffects::GetModels(const std::string& ofType) {
    std::list<std::string> models;
    wxXmlNode* root = _rgbEffects->GetRoot();
    if (root == nullptr) return {};
    for (wxXmlNode* n = root->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetName() == "models") {
            for (wxXmlNode* nn = n->GetChildren(); nn != nullptr; nn = nn->GetNext()) {
                if (nn->GetName() == "model") {
                    std::string displayAs = nn->GetAttribute("DisplayAs").ToStdString();
                    bool match = (displayAs == ofType);
                    // Handle legacy DisplayAs values: "Horiz Matrix"/"Vert Matrix" -> "Matrix",
                    // "Tree 360"/"Tree Flat"/"Tree Ribbon"/etc. -> "Tree"
                    if (!match && ofType == "Matrix")
                        match = (displayAs == "Horiz Matrix" || displayAs == "Vert Matrix");
                    else if (!match && ofType == "Tree")
                        match = (displayAs.size() > 4 && displayAs.rfind("Tree", 0) == 0 && displayAs[4] == ' ');
                    if (match)
                        models.push_back(nn->GetAttribute("name").ToStdString());
                }
            }
        }
    }
    return models;
}

wxXmlNode* RGBEffects::GetModel(const std::string& model) {
    wxXmlNode* root = _rgbEffects->GetRoot();
    if (root == nullptr) return {};
    for (wxXmlNode* n = root->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetName() == "models") {
            for (wxXmlNode* nn = n->GetChildren(); nn != nullptr; nn = nn->GetNext()) {
                if (nn->GetName() == "model") {
                    if (nn->GetAttribute("name") == model) {
                        return nn;
                    }
                }
            }
        }
    }
    return nullptr;
}
