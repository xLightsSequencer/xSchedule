#pragma once

/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include <algorithm>
#include <iterator>
#include <list>

// The entry to select once item has been deleted from items: the one that takes its place, or the one before it
// when it was the last. nullptr when nothing is left. Call it before item is deleted.
template<typename T>
T* SelectionAfterDelete(const std::list<T*>& items, const T* item)
{
    auto it = std::find(items.begin(), items.end(), item);
    if (it == items.end()) return nullptr;
    if (std::next(it) != items.end()) return *std::next(it);
    return it == items.begin() ? nullptr : *std::prev(it);
}
