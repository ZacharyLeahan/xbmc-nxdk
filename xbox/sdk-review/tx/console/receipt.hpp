// SPDX-License-Identifier: MIT
// Copyright (c) 2027 Zach Leahan
#pragma once
#include <xodk/debug/screen.hpp>
#include <xodk/graphics/video.hpp>
#include <xodk/title/title.h>
#include <cstdio>
#include <cstdarg>
#include <chrono>
#include <thread>
#include <fcntl.h>
#include <unistd.h>
constexpr char receipt[] = "D:\\probe.log";
static bool bad;
void Log(const char *format, ...)
{
    char buf[768];
    va_list args;
    va_start(args, format);
    int n = std::vsnprintf(buf, sizeof buf, format, args);
    va_end(args);
    int fd = open(receipt, O_WRONLY | O_APPEND);
    if (fd < 0 || n <= 0 || n >= int(sizeof buf) || write(fd, buf, n) != n)
        bad = true;
    if (fd >= 0 && close(fd) != 0)
        bad = true;
}
void Begin(const char *mode)
{
    int fd = open(receipt, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0 || close(fd) != 0 || !xodk::graphics::video::SetMode(640, 480, 32, 0))
        xodk_title_launch_dashboard(XODK_TITLE_DASHBOARD_PAGE_MAIN);
    Log("start %s\n", mode);
    xodk::debug::screen::Print("XODK NIC test %s\n", mode);
}
[[noreturn]] void End(bool ok)
{
    Log("final %s\n", ok && !bad ? "PASS" : "FAIL");
    xodk::debug::screen::Print("%s, returning to dashboard\n", ok && !bad ? "PASS" : "FAIL");
    std::this_thread::sleep_for(std::chrono::seconds(3));
    xodk_title_launch_dashboard(XODK_TITLE_DASHBOARD_PAGE_MAIN);
}
