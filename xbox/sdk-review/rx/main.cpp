// SPDX-License-Identifier: MIT
#include "receipt.hpp"
#include <xodk/network/network.h>
#include <xodk/network/nic.h>
#include <xodk/network/nic.hpp>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <atomic>
#include <cstring>

using namespace std::chrono_literals;
namespace nic = xodk::network::nic;
constexpr unsigned target = 2097152;
static sockaddr_in host{};
std::atomic<unsigned> finished{}, errors{};
std::atomic<bool> stop{};
static unsigned char expected[8192];
static unsigned char incoming[2][8192];
void Load()
{
    unsigned value = 1;
    while (!stop) {
        for (int i = 0; i < 4096; ++i)
            value = value * 1664525 + 1013904223;
        asm volatile("" : "+r"(value));
#ifdef YIELD_WORKERS
        std::this_thread::sleep_for(2ms);
#endif
    }
}
void Receive(int id)
{
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    timeval timeout{8,0};
    unsigned total = 0;
    if (fd >= 0 && setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0 &&
        connect(fd, reinterpret_cast<sockaddr *>(&host), sizeof host) == 0) {
        while (total < target) {
            int n = recv(fd, incoming[id], sizeof incoming[id] - (total % sizeof expected), 0);
            if (n <= 0 || std::memcmp(incoming[id], expected + total % sizeof expected, n) != 0)
                break;
            total += n;
        }
    }
    if (fd >= 0)
        close(fd);
    if (total != target)
        ++errors;
    ++finished;
}
void Trial(bool busy)
{
    stop = false;
    finished = 0;
    std::thread a,b;
    if (busy) {
        a = std::thread(Load);
        b = std::thread(Load);
    }
    std::thread one(Receive,0), two(Receive,1);
    unsigned samples = 0;
#ifdef HAS_STATS
    auto initial = nic::GetReceiveStatistics();
    size_t low = initial.capacity;
#endif
    while (finished != 2) {
        ++samples;
#ifdef HAS_STATS
        auto s = nic::GetReceiveStatistics();
        if (s.capacity != 64 || s.available > s.capacity)
            ++errors;
        if (s.available < low)
            low = s.available;
#endif
        std::this_thread::sleep_for(2ms);
    }
    stop = true;
    if (busy) {
        a.join();
        b.join();
    }
    one.join();
    two.join();
    std::this_thread::sleep_for(300ms);
    Log("load %d complete %u errors %u samples %u\n",busy,finished.load(),errors.load(),samples);
#ifdef HAS_STATS
    auto final = xodk_nic_get_receive_statistics();
    Log("capacity %u low %u returned %u no-buffer %u link %u\n",unsigned(final.capacity),unsigned(low),unsigned(final.available),
        final.no_buffer_events-initial.noBufferEvents, final.link_changes-initial.linkChanges);
    if (samples == 0 || final.capacity != 64 || final.available != 64)
        ++errors;
#endif
}
int main()
{
    Begin("receive");
    std::thread([] {
        std::this_thread::sleep_for(85s);
        End(false);
    }).detach();
    char ip[32]{};
    int fd = open("D:\\host.txt",O_RDONLY);
    if (fd < 0 || read(fd,ip,sizeof ip-1) <= 0 || close(fd) != 0 || inet_pton(AF_INET,ip,&host.sin_addr) != 1)
        End(false);
    host.sin_family = AF_INET;
    host.sin_port = htons(19895);
    for (unsigned i=0;i<sizeof expected;++i)
        expected[i]=i%251;
#ifdef HAS_STATS
    if (nic::GetReceiveStatistics().capacity != 0)
        End(false);
#endif
    if (xodk_network_initialize(nullptr) != XODK_NETWORK_INITIALIZE_SUCCESS)
        End(false);
    Trial(false);
    Trial(true);
    xodk_network_shutdown();
#ifdef HAS_STATS
    if (nic::GetReceiveStatistics().capacity != 0)
        ++errors;
#endif
    End(errors == 0);
}
