// SPDX-License-Identifier: MIT
#include "receipt.hpp"
#include <xodk/media/video.h>
#include <xodk/media/video.hpp>
#include <algorithm>
#include <cstring>
namespace v = xodk::media::video;
static constexpr unsigned char clip[]{
#include "fixture.inc"
};
static constexpr char file[] = "D:\\fixture.mpg";

#ifdef WITH_READER
size_t Read(void *context, int64_t offset, void *out, size_t count)
{
    if (offset < 0 || offset >= int64_t(sizeof clip) || count > sizeof clip - size_t(offset)) {
        bad = true;
        return 0;
    }
    count = std::min(count, *static_cast<size_t *>(context));
    std::memcpy(out, clip + offset, count);
    return count;
}
#endif

struct Picture {
    double time;
    uint32_t sum;
};
Picture reference[320];
unsigned total;
uint32_t Fold(uint32_t sum, v::Plane plane)
{
    for (unsigned y = 0; y < plane.height; ++y)
        for (unsigned x = 0; x < plane.width; ++x)
            sum = (sum ^ plane.data[y * plane.pitch + x]) * 16777619u;
    return sum;
}
bool Run(size_t fragment)
{
    v::Video *movie = nullptr;
#ifdef WITH_READER
    if (fragment) {
        if (v::OpenReader({&fragment, sizeof clip, Read}, &movie) != v::OpenResult::SUCCESS)
            return false;
    } else
#endif
    if (v::Open(file, &movie) != v::OpenResult::SUCCESS)
        return false;
    bool ok = true;
    unsigned count = 0;
    for (double seconds : {0.0, 1.6, 0.4, 0.0}) {
        unsigned begin = count;
        ok &= v::Seek(*movie, seconds);
        v::Frame frame{};
        while (count < 320 && v::NextFrame(*movie, &frame)) {
            auto sum = Fold(Fold(Fold(2166136261u, frame.luma), frame.blueDifference), frame.redDifference);
            if (!fragment)
                reference[count] = {frame.time, sum};
            else
                ok &= reference[count].time == frame.time && reference[count].sum == sum;
            ++count;
        }
        Log("fragment %u seek %d frames %u\n", unsigned(fragment), int(seconds * 100), count - begin);
        ok &= count > begin && count < 320;
        if (seconds == 0)
            ok &= count - begin == 75;
    }
    v::Close(movie);
    if (!fragment)
        total = count;
    return ok && count == total;
}
int main()
{
    Begin("reader");
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(90));
        End(false);
    }).detach();
    int fd = open(file, O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0)
        End(false);
    bool ok = write(fd, clip, sizeof clip) == sizeof clip;
    ok &= close(fd) == 0;
    ok &= Run(0);
    ok &= std::remove(file) == 0;
#ifdef WITH_READER
    for (size_t fragment : {3, 997, 65536})
        ok &= Run(fragment);
    size_t cap = 127;
    xodk_media_video *video = nullptr;
    auto result = xodk_media_open_video_reader({&cap, sizeof clip, Read}, &video);
    xodk_media_frame first{};
    bool c = result == XODK_MEDIA_OPEN_SUCCESS && xodk_media_next_frame(video, &first) && first.time == reference[0].time;
    xodk_media_close_video(video);
    Log("C reader %d\n", c);
    ok &= c;
#endif
    Log("reference frames %u parity %d\n", total, ok);
    End(ok);
}
