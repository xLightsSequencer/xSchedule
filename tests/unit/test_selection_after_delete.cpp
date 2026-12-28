// The playlist editor keeps your place after a step or item is deleted (issue #257).

#include <catch2/catch_test_macros.hpp>

#include "PlayList/SelectionAfterDelete.h"

TEST_CASE("Deleting an entry selects its neighbour", "[playlist]") {
    int one = 1, two = 2, three = 3, other = 4;
    const std::list<int*> items{ &one, &two, &three };

    CHECK(SelectionAfterDelete(items, &one) == &two);
    CHECK(SelectionAfterDelete(items, &two) == &three);
    // the last one: the one before it
    CHECK(SelectionAfterDelete(items, &three) == &two);

    CHECK(SelectionAfterDelete(items, &other) == nullptr);
    CHECK(SelectionAfterDelete(std::list<int*>{ &one }, &one) == nullptr);
    CHECK(SelectionAfterDelete(std::list<int*>{}, &one) == nullptr);
}
