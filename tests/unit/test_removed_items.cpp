// A show with items of a type that was removed: the notice says where they are (issue #246).

#include <catch2/catch_test_macros.hpp>

#include "RemovedItems.h"

#include <wx/sstream.h>
#include <wx/xml/xml.h>

#include <string>
#include <vector>

static std::vector<std::string> Find(const std::string& content) {
    wxXmlDocument doc;
    wxStringInputStream in("<?xml version=\"1.0\" encoding=\"UTF-8\"?><xSchedule><Options/>" + content + "</xSchedule>");
    REQUIRE(doc.Load(in));
    return FindPJLinkItems(doc.GetRoot());
}

TEST_CASE("PJLink items are found with their playlist and step", "[playlist]") {
    CHECK(Find("").empty());
    CHECK(Find("<PlayList Name=\"Evening\"><PlayListStep Name=\"On\"><PLIProjector/></PlayListStep></PlayList>").empty());

    const auto items = Find("<PlayList Name=\"Evening\"><PlayListStep Name=\"Lights\"><PLIDelay/></PlayListStep>"
                            "<PlayListStep Name=\"Screen on\"><PLIDelay/><PLIPJLink/></PlayListStep><Schedule/></PlayList>"
                            "<PlayList Name=\"Late\"><PlayListStep><PLIPJLink/></PlayListStep></PlayList>");
    CHECK(items == std::vector<std::string>{ "playlist 'Evening', step 'Screen on'", "playlist 'Late', a step without a name" });
}

TEST_CASE("The notice about PJLink items names the first and counts the others", "[playlist]") {
    CHECK(PJLinkNotice({}).empty());
    CHECK(PJLinkNotice({ "playlist 'Evening', step 'On'" }) ==
          "PJLink items no longer exist: set up the projector item in playlist 'Evening', step 'On'.");
    CHECK(PJLinkNotice({ "playlist 'Evening', step 'On'", "playlist 'Late', step 'Off'", "x" }) ==
          "PJLink items no longer exist: set up the projector item in playlist 'Evening', step 'On' and 2 more (see the log).");
}
