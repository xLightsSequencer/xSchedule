// The status of serial controllers is worked out on the main thread, so it must not wait for the network or a port (issue #183).

#include <catch2/catch_test_macros.hpp>

#include "SerialPing.h"

#include "outputs/OutputManager.h"

namespace {
ControllerSerial* AddSerial(OutputManager& om, const std::string& model, const std::string& port) {
    auto* c = new ControllerSerial(&om);
    c->SetModel(model);
    c->SetProtocol("DMX");
    c->SetPort(port);
    om.AddController(c);
    return c;
}
} // namespace

TEST_CASE("Only a serial port on an FPP is pinged over the network", "[ping]") {
    OutputManager om;
    CHECK(SerialPing::IsOverNetwork(AddSerial(om, "FPP", "192.0.2.1:ttyUSB0")));
    CHECK_FALSE(SerialPing::IsOverNetwork(AddSerial(om, "", "COM250")));
    CHECK_FALSE(SerialPing::IsOverNetwork(nullptr));
}

TEST_CASE("The state of a local serial port while output is on", "[ping]") {
    OutputManager om;
    auto* serial = AddSerial(om, "", "XSNOSUCHPORT");

    SECTION("a port that didn't open is not opened again to find out") {
        serial->GetSerialOutput()->Open();
        CHECK(SerialPing::WhileOutputOn(serial) == Output::PINGSTATE::PING_ALLFAILED);
    }
    SECTION("inactive, so never opened") {
        serial->SetActive("Inactive");
        CHECK(SerialPing::WhileOutputOn(serial) == Output::PINGSTATE::PING_ALLFAILED);
    }
    SECTION("no port chosen") {
        serial->SetPort("");
        CHECK(SerialPing::WhileOutputOn(serial) == Output::PINGSTATE::PING_ALLFAILED);
    }
    SECTION("open") {
        // "NotConnected" is the one port that counts as open without any hardware
        serial->SetPort("NotConnected");
        serial->GetSerialOutput()->Open();
        CHECK(SerialPing::WhileOutputOn(serial) == Output::PINGSTATE::PING_OPEN);
    }
}
