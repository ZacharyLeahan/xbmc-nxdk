// SPDX-License-Identifier: MIT
#include <xodk/runtime/memory.hpp>
#include <xodk/title/title.h>
#include <cstdio>

int main()
{
    const auto total = xodk::runtime::memory::GetTotalMemoryBytes();
    const auto free = xodk::runtime::memory::GetAvailableMemoryBytes();
    if (auto *result = std::fopen("D:\\probe.log", "wx")) {
        std::fprintf(result, "total %u available %u\n", unsigned(total), unsigned(free));
        std::fclose(result);
    }
    xodk_title_launch_dashboard(XODK_TITLE_DASHBOARD_PAGE_MAIN);
}
