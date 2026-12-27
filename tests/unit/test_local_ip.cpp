// The Local IP option: it replaces the local IPs set in xLights and puts them back when it is cleared.

#include <catch2/catch_test_macros.hpp>

#include "LocalIPOverride.h"
#include "outputs/ControllerEthernet.h"
#include "outputs/ControllerNull.h"
#include "outputs/OutputManager.h"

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
