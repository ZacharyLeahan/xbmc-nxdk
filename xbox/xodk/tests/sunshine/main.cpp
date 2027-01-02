// SPDX-License-Identifier: GPL-2.0-or-later
#include "sunshine/VideoReceiver.h"
#include "sunshine/HostInfo.h"
#include "XboxYuy2Pack.h"
#include <xodk/network/network.hpp>
#include <xodk/network/sockets.hpp>
#include <xodk/graphics/video.hpp>
#include <SDL3/SDL.h>
#include <array>
#include <cstring>
#include <string>
#include <thread>
extern "C" {
#include <libavcodec/avcodec.h>
}

using namespace std::chrono_literals;
using namespace xodk::network;
using KODI::Xbox::Sunshine::VideoReceiver;
static volatile struct
{
  char marker[16];
  unsigned stage, host, packets, frames, decoded, presented, rejected, hash, error, done;
} report{"KODISUNSHINEX01"};

#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

static int Run()
{
  report.stage = 1;
  CHECK(xodk::graphics::video::SetMode(640, 480, 32, 0));
  Ipv4Settings settings{AddressMode::DHCP};
  CHECK(Initialize(&settings) == InitializeResult::SUCCESS);
  const Ipv4Address pc{{10, 0, 2, 2}};
  report.stage = 2;
  const auto host = KODI::Xbox::Sunshine::QueryHost(pc, 51989);
  CHECK(host && host->name == "OmegaLab" && host->httpsPort == 51984 &&
        !host->busy && (host->codecs & 1));
  report.host = 1;
  report.stage = 3;
  CHECK(SDL_Init(SDL_INIT_VIDEO));
  SDL_Window* window{};
  SDL_Renderer* renderer{};
  CHECK(SDL_CreateWindowAndRenderer("Sunshine video test",640,480,0,&window,&renderer));
  auto texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_YUY2, SDL_TEXTUREACCESS_STREAMING,320,180);
  CHECK(texture);
  auto codec = avcodec_find_decoder(AV_CODEC_ID_H264);
  CHECK(codec);
  auto ctx = avcodec_alloc_context3(codec);
  auto packet = av_packet_alloc();
  auto frame = av_frame_alloc();
  CHECK(ctx && packet && frame);
  ctx->thread_count = 1;
  ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
  CHECK(avcodec_open2(ctx,codec,nullptr) == 0);
  UdpSocket socket;
  CHECK(Bind(socket, 50010) == Result::SUCCESS);
  const Endpoint fixture{pc, 52008};
  const std::string ping = "OMEGA-VIDEO-TEST";
  CHECK(SendTo(socket,fixture,std::as_bytes(std::span(ping))) == Result::SUCCESS);
  report.stage = 4;
  std::array<uint8_t,1536> buffer{};
  VideoReceiver video;
  unsigned hash = 0;
  bool needKey = true;
  for (unsigned i = 0; i < 4096; ++i)
  {
    size_t n{};
    Endpoint sender{};
    CHECK(ReceiveFrom(socket,std::as_writable_bytes(std::span(buffer)),&n,&sender,5s) == Result::SUCCESS);
    if (sender.address != pc || sender.port != fixture.port)
      continue;
    if (n == 4 && std::memcmp(buffer.data(),"DONE",4) == 0)
      break;
    report.packets = report.packets + 1;
    auto result = video.Push({buffer.data(),n});
    if (result == VideoReceiver::Result::Rejected)
    {
      report.rejected = report.rejected + 1;
      needKey = true;
      continue;
    }
    if (result != VideoReceiver::Result::Complete)
      continue;
    if (video.Frame() != report.frames + 1)
      needKey = true;
    report.frames = video.Frame();
    if (needKey && !video.Key())
      continue;
    if (needKey)
      avcodec_flush_buffers(ctx);
    needKey = false;
    auto bytes = video.Picture();
    CHECK(av_new_packet(packet, bytes.size()) == 0);
    std::memcpy(packet->data,bytes.data(),bytes.size());
    int rc = avcodec_send_packet(ctx,packet);
    av_packet_unref(packet);
    CHECK(rc == 0 && avcodec_receive_frame(ctx,frame) == 0);
    CHECK(frame->width == 320 && frame->height == 180 && frame->format == AV_PIX_FMT_YUV420P &&
          !frame->decode_error_flags);
    report.decoded = report.decoded + 1;
    for (int p=0; p<3; ++p)
      for (int y=0; y<(180 >> !!p); ++y)
        for (int x=0; x<(320 >> !!p); ++x)
          hash = hash * 33 + frame->data[p][y*frame->linesize[p]+x];
    report.hash = hash;
    void* pixels{};
    int pitch{};
    CHECK(SDL_LockTexture(texture,nullptr,&pixels,&pitch));
    XboxVideo::PackYuy2(static_cast<uint8_t*>(pixels),pitch,320,180,frame->data,frame->linesize);
    SDL_UnlockTexture(texture);
    av_frame_unref(frame);
    SDL_FRect rect{0,60,640,360};
    SDL_SetRenderDrawColor(renderer,0,0,0,255);
    CHECK(SDL_RenderClear(renderer) && SDL_RenderTexture(renderer,texture,nullptr,&rect));
    SDL_SetRenderDrawColor(renderer,255,255,255,255);
    SDL_RenderDebugTextFormat(renderer,12,24,"Kodi / PC Games    Sunshine: %s    H.264 test frame %u",
                              host->name.c_str(), video.Frame());
    CHECK(SDL_RenderPresent(renderer));
    report.presented = report.presented + 1;
  }
  CHECK(report.presented > 0);
  report.stage = 5;
  return 0;
}

int main()
{
  report.error = Run();
  report.done = 0x1234abcd;
  for (;;) std::this_thread::sleep_for(1s);
}
