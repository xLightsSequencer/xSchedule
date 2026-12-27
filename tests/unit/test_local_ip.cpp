// The Local IP option: it replaces the local IPs set in xLights and puts them back when it is cleared.

#include <catch2/catch_test_macros.hpp>

#include "LocalIPOverride.h"
#include "outputs/ControllerEthernet.h"
#include "outputs/ControllerNull.h"
#include "outputs/OutputManager.h"

#include <pugixml.hpp>

#include <string>

namespace {
struct Controllers {
    OutputManager om;
    ControllerEthernet* own = new ControllerEthernet(&om);
    ControllerEthernet* none = new ControllerEthernet(&om);

    Controllers() {
        om.AddController(own);
        om.AddController(new ControllerNull(&om));
        om.AddController(none);
        own->SetForceLocalIP("10.0.0.5");
        om.SetGlobalForceLocalIP("10.0.0.1");
    }
};
} // namespace

TEST_CASE("The Local IP option goes before the local IPs from xLights", "[localip]") {
    Controllers c;
    LocalIPOverride local;
    local.Set(c.om, "10.0.0.9");
    CHECK(c.om.GetGlobalForceLocalIP() == "10.0.0.9");
    CHECK(c.own->GetForceLocalIP() == "10.0.0.9");
    CHECK(c.own->GetFirstOutput()->GetForceLocalIP() == ""); // its own would go first
    CHECK(c.none->GetForceLocalIP() == "10.0.0.9");
}

TEST_CASE("Clearing the Local IP option puts back the local IPs from xLights", "[localip]") {
    Controllers c;
    const auto before = c.om.GetControllers();
    LocalIPOverride local;

    SECTION("after one address") {
        local.Set(c.om, "10.0.0.9");
    }
    SECTION("after changing the address") {
        local.Set(c.om, "10.0.0.9");
        local.Set(c.om, "10.0.0.8");
        CHECK(c.own->GetForceLocalIP() == "10.0.0.8");
    }
    SECTION("after setting it a second time") {
        local.Set(c.om, "10.0.0.9");
        local.Set(c.om, "");
        local.Set(c.om, "10.0.0.8");
    }
    SECTION("when it was never set") {
    }

    local.Set(c.om, "");
    CHECK(c.om.GetGlobalForceLocalIP() == "10.0.0.1");
    CHECK(c.own->GetControllerForceLocalIP() == "10.0.0.5");
    CHECK(c.own->GetFirstOutput()->GetForceLocalIP() == "10.0.0.5");
    CHECK(c.none->GetControllerForceLocalIP() == "");
    CHECK(c.none->GetForceLocalIP() == "10.0.0.1");
    CHECK(c.om.GetControllers() == before); // the same controllers: the pinger points to them
}

TEST_CASE("Clearing the Local IP option leaves the outputs as they were loaded", "[localip]") {
    // a controller read from the networks file doesn't pass its local IP on to its outputs, so the restored one mustn't
    // start to: setting and clearing the option would then change where output goes
    pugi::xml_document doc;
    REQUIRE(doc.load_string(R"(<Controller Id="1" Name="A" Type="Ethernet" ActiveState="Active" IP="127.0.0.1" Protocol="DDP" ForceLocalIP="10.0.0.5">
        <network NetworkType="DDP" ComPort="127.0.0.1" BaudRate="1" MaxChannels="30" ChannelsPerPacket="1440"/></Controller>)"));
    OutputManager om;
    auto* controller = dynamic_cast<ControllerEthernet*>(Controller::Create(&om, doc.document_element(), ""));
    REQUIRE(controller != nullptr);
    om.AddController(controller);
    REQUIRE(controller->GetControllerForceLocalIP() == "10.0.0.5");
    REQUIRE(controller->GetFirstOutput() != nullptr);
    const std::string loaded = controller->GetFirstOutput()->GetForceLocalIP();

    LocalIPOverride local;
    local.Set(om, "10.0.0.9");
    CHECK(controller->GetFirstOutput()->GetForceLocalIP() == "");
    local.Set(om, "");
    CHECK(controller->GetControllerForceLocalIP() == "10.0.0.5");
    CHECK(controller->GetFirstOutput()->GetForceLocalIP() == loaded);
}
