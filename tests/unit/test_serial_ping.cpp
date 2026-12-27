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

TEST_CASE("A serial controller on an FPP is pinged when it is active and has an address", "[ping]") {
    OutputManager om;
    auto* serial = AddSerial(om, "FPP", "192.0.2.1:ttyUSB0");
    CHECK(SerialPing::HasPinger(serial));
    serial->SetActive("Inactive");
    CHECK_FALSE(SerialPing::HasPinger(serial));

    CHECK_FALSE(SerialPing::HasPinger(AddSerial(om, "FPP", "NotConnected")));
    CHECK_FALSE(SerialPing::HasPinger(AddSerial(om, "FPP", "ttyUSB0")));
    CHECK_FALSE(SerialPing::HasPinger(AddSerial(om, "", "COM250")));
    CHECK_FALSE(SerialPing::HasPinger(nullptr));
}

TEST_CASE("Ping events hear about an address from one pinger", "[ping]") {
    struct FakePinger {
        std::string ip;
        bool inactive;
        const std::string& GetIP() const { return ip; }
        bool IsInactive() const { return inactive; }
    };
    FakePinger network{ "192.0.2.1", false };
    FakePinger inactive{ "192.0.2.2", true };
    const std::list<FakePinger*> pingers{ &network, &inactive };
    CHECK_FALSE(SerialPing::TellsPingEvents("192.0.2.1", pingers));
    CHECK(SerialPing::TellsPingEvents("192.0.2.2", pingers)); // an inactive controller is never pinged
    CHECK(SerialPing::TellsPingEvents("192.0.2.3", pingers));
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
