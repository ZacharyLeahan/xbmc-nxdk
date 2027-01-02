// SPDX-License-Identifier: MIT
#include "receipt.hpp"
#include <xodk/console/kernel.h>
#include <vector>
#include <stdexcept>
void Raise(int value, int &count);
struct Marker {
    int &count;
    ~Marker() { ++count; }
};
int main()
{
    MM_STATISTICS stats{};
    stats.Length = sizeof stats;
    auto result = MmQueryStatistics(&stats);
    Begin("unwind");
    Log("query %ld committed %lu\n", long(result), static_cast<unsigned long>(stats.ImagePagesCommitted));
    int count = 0, caught = 0, library = 0;
    for (int i = 0; i < 100; ++i) {
        try {
            Marker m{count};
            Raise(i, count);
        } catch (int value) {
            if (value == i)
                ++caught;
        } catch (...) {
            End(false);
        }
        try {
            std::vector<int> empty;
            std::ignore = empty.at(1);
        } catch (const std::out_of_range &) {
            ++library;
        }
    }
    Log("cleanups %d caught %d library %d\n",count,caught,library);
    End(result == 0 && count == 200 && caught == 100 && library == 100);
}
