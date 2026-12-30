#pragma once

#include <cstdlib>
#include <list>
#include <string>

#include <wx/xml/xml.h>

#include "ModelStartChannel.h"

class RGBEffects {
    wxXmlDocument* _rgbEffects = nullptr;

public:
    RGBEffects();
    ~RGBEffects() {
        if (_rgbEffects != nullptr) {
            delete _rgbEffects;
        }
    }
    std::list<std::string> GetModels(const std::string& ofType);
    // nullptr when there is no such model (e.g. renamed or deleted in xLights) or no layout could be loaded
    wxXmlNode* GetModel(const std::string& model);
    // of one of the models above, in a form OutputManager::DecodeStartChannel() understands
    std::string GetStartChannel(const wxXmlNode* model) const {
        return GetModelStartChannel(_rgbEffects->GetRoot(), model);
    }

    // xLights 2026 replaced the generic parm1/2/3 model attributes with named ones: NumStrings, NodesPerString and
    // StrandsPerString on matrix, tree and sphere models, CustomWidth/CustomHeight on custom models. Layouts saved by
    // older versions only have the parm names, so fall back to those (as xLights does).
    static long GetStrings(const wxXmlNode* model) {
        return GetLong(model, "NumStrings", "parm1", 0);
    }
    static long GetNodesPerString(const wxXmlNode* model) {
        return GetLong(model, "NodesPerString", "parm2", 0);
    }
    static long GetStrandsPerString(const wxXmlNode* model) {
        return GetLong(model, "StrandsPerString", "parm3", 1);
    }
    static long GetCustomWidth(const wxXmlNode* model) {
        return GetLong(model, "CustomWidth", "parm1", 0);
    }
    static long GetCustomHeight(const wxXmlNode* model) {
        return GetLong(model, "CustomHeight", "parm2", 0);
    }
    // True when the model's strings run up and down rather than across
    static bool IsVertical(const wxXmlNode* model) {
        wxString displayAs = model->GetAttribute("DisplayAs");
        if (displayAs == "Horiz Matrix") return false;
        if (displayAs == "Vert Matrix") return true;
        if (displayAs == "Matrix") return model->GetAttribute("Vertical", "false") == "true";
        if (displayAs.StartsWith("Tree")) return model->GetAttribute("StrandDir", "Vertical") != "Horizontal";
        return true;
    }

private:
    static long GetLong(const wxXmlNode* model, const wxString& name, const wxString& legacyName, long def) {
        wxString value;
        if (!model->GetAttribute(name, &value) || value.empty()) {
            if (!model->GetAttribute(legacyName, &value) || value.empty()) {
                return def;
            }
        }
        return std::strtol(value.ToStdString().c_str(), nullptr, 10);
    }
};
