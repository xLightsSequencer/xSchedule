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

#include "OutputProcess.h"

#include <cstdlib>

class OutputProcessRemap : public OutputProcess
{
    // the target in any start channel format ("1000", "#2:1", ">Controller:1"), decoded like the start channel
    std::string _to;
    size_t _toChannel = 0;
    size_t _channels;

    size_t GetToAsNumber();

    public:

        OutputProcessRemap(OutputManager* outputManager, wxXmlNode* node);
        OutputProcessRemap(OutputManager* outputManager);
        OutputProcessRemap(const OutputProcessRemap& op);
        OutputProcessRemap(OutputManager* outputManager, std::string _startChannel, const std::string& to, size_t p2, const std::string& description);
        OutputProcessRemap(OutputManager* outputManager, std::string _startChannel, size_t p1, size_t p2, const std::string& description);
        virtual ~OutputProcessRemap() {}
        virtual wxXmlNode* Save() override;
        virtual void Frame(uint8_t* buffer, size_t size, std::list<OutputProcess*>& processes) override;
        std::string GetTo() const { return _to; }
        // To as a plain channel number; 0 when it is given another way (use GetTo())
        virtual size_t GetP1() const override { return std::strtoul(_to.c_str(), nullptr, 10); }
        virtual size_t GetP2() const override { return _channels; }
        virtual std::string GetType() const override { return "Remap"; }
};
