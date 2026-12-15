// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxMusic.h"
#ifdef KODI_XODK_APPLICATION
#include "InternetRadio.h"
#endif
#include "NXDKPlayer.h"
#include "XboxAudio.h"
#include "cores/DataCacheCore.h"
#include "utils/log.h"
#include "utils/StringUtils.h"
#include "URL.h"
#include <cstring>
#include <mutex>
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
#include "XboxFFmpegAudio.h"
#endif
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_SIMD
#define DR_MP3_NO_STDIO
#include "../../lib/dr_mp3.h"

namespace
{
std::atomic<unsigned> levels{0};
#ifdef KODI_XODK_APPLICATION
std::atomic<bool> captureWaveform{false};
std::mutex waveformMutex;
short waveform[2][512]{};

void PublishWaveform(const float* pcm, int frames)
{
  if (!captureWaveform.load(std::memory_order_relaxed)) return;
  std::lock_guard<std::mutex> lock(waveformMutex);
  const int count = std::min(frames, 512);
  for (int channel = 0; channel < 2; ++channel)
  {
    std::fill_n(waveform[channel], 512 - count, 0);
    for (int i = 0; i < count; ++i)
    {
      const float value = pcm[2 * (frames - count + i) + channel];
      waveform[channel][512 - count + i] = static_cast<short>(32767 * std::clamp(value, -1.f, 1.f));
    }
  }
}
#endif
size_t Read(void* context, void* out, size_t size)
{
  // dr_mp3 treats a short read as EOF. HTTP can return a partial TCP segment.
  auto& file = *static_cast<XFILE::CFile*>(context);
  size_t total = 0;
  while (total < size)
  {
    const auto count = file.Read(static_cast<uint8_t*>(out) + total, size - total);
    if (count <= 0)
      break;
    total += static_cast<size_t>(count);
  }
  return total;
}
drmp3_bool32 Seek(void* context, int offset, drmp3_seek_origin origin)
{
  return static_cast<XFILE::CFile*>(context)->Seek(offset, origin == DRMP3_SEEK_SET ? SEEK_SET :
                                                       origin == DRMP3_SEEK_CUR ? SEEK_CUR : SEEK_END) >= 0;
}
drmp3_bool32 Tell(void* context, drmp3_int64* position)
{
  *position = static_cast<XFILE::CFile*>(context)->GetPosition();
  return *position >= 0;
}
}
#ifdef KODI_XODK_APPLICATION
void CXboxMusic::EnableWaveform(bool enabled)
{
  std::lock_guard<std::mutex> lock(waveformMutex);
  std::memset(waveform, 0, sizeof(waveform));
  captureWaveform = enabled;
}
void CXboxMusic::GetWaveform(short (&samples)[2][512])
{
  std::lock_guard<std::mutex> lock(waveformMutex);
  std::memcpy(samples, waveform, sizeof(waveform));
}
#endif
struct CXboxMusic::Decoder
{
#ifdef KODI_XODK_APPLICATION
  std::shared_ptr<KODI::Xbox::Radio::Stream> radio;
#endif
  drmp3 mp3{};
  bool initialized{false};
  std::array<float, 2048> pcm;
  unsigned channels{};
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  std::unique_ptr<CXboxFFmpegAudio> audio;
  bool flac{false};
#endif
};
CXboxMusic::CXboxMusic() : m_decoder(std::make_unique<Decoder>()) {}
CXboxMusic::~CXboxMusic()
{
  levels = 0;
  if (m_decoder->initialized) drmp3_uninit(&m_decoder->mp3);
}
std::array<float, 2> CXboxMusic::Levels()
{
  const unsigned sample = levels.load();
  return {float(sample & 65535) / 65535, float(sample >> 16) / 65535};
}
bool CXboxMusic::Supports(const std::string& path)
{
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  if (StringUtils::EndsWithNoCase(path, ".wma") || StringUtils::EndsWithNoCase(path, ".flac")) return true;
#endif
  return StringUtils::EndsWithNoCase(path, ".mp3");
}

const char* CXboxMusic::CodecName() const
{
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  if (m_decoder->audio) return m_decoder->flac ? "flac" : "wmav2";
#endif
  return "mp3";
}

bool CXboxMusic::Open(const std::string& path, CNXDKPlayer& p)
{
  auto& mp3 = m_decoder->mp3;
#ifdef KODI_XODK_APPLICATION
  if (path == KODI::Xbox::Radio::STREAM)
  {
    m_decoder->radio = KODI::Xbox::Radio::Open();
    if (!m_decoder->radio ||
        !drmp3_init(&mp3, KODI::Xbox::Radio::Read, nullptr, nullptr, nullptr,
                    m_decoder->radio.get(), nullptr))
      return false;
    m_decoder->initialized = true;
    if (mp3.channels < 1 || mp3.channels > 2 || !mp3.sampleRate)
      return false;
    m_decoder->channels = mp3.channels;
    p.m_rate = mp3.sampleRate;
    KODI::Xbox::Radio::Decoding(*m_decoder->radio);
    p.m_duration = 0;
    return true;
  }
#endif
  if (!p.m_file.Open(path)) return false;
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  const auto filename = CURL(path).GetFileName();
  m_decoder->flac = StringUtils::EndsWithNoCase(filename, ".flac");
  if (m_decoder->flac || StringUtils::EndsWithNoCase(filename, ".wma"))
  {
    m_decoder->audio = std::make_unique<CXboxFFmpegAudio>();
    // The FFmpeg reader returns interleaved stereo, including for mono files.
    m_decoder->channels = 2;
    return m_decoder->audio->Open(p.m_file, m_decoder->flac, p.m_rate, p.m_duration);
  }
#endif
  if (!drmp3_init(&mp3, Read, Seek, Tell, nullptr, &p.m_file, nullptr))
    return false;
  m_decoder->initialized = true;
  if (mp3.channels < 1 || mp3.channels > 2 || !mp3.sampleRate) return false;
  m_decoder->channels = mp3.channels;
  p.m_rate = mp3.sampleRate;
  // Xing/Info gives an immediate duration. Avoid scanning an unindexed track on the GUI thread.
  if (mp3.totalPCMFrameCount != DRMP3_UINT64_MAX)
    p.m_duration = double(drmp3_get_pcm_frame_count(&mp3)) / p.m_rate;
  return true;
}
bool CXboxMusic::Run(CNXDKPlayer& p)
{
  auto& mp3 = m_decoder->mp3;
  auto& pcm = m_decoder->pcm;
  int64_t cursor = 0;
  bool ended = false;
  bool paused = false;
  if (p.m_start > 0) p.m_seek = static_cast<int64_t>(p.m_start * 1000);
  XboxPauseAudio(p.m_audioDevice, false);
  while (!p.m_bStop)
  {
    if (paused != p.m_paused.load())
    {
      paused = p.m_paused;
      XboxPauseAudio(p.m_audioDevice, paused);
      if (paused)
      {
        levels = 0;
#ifdef KODI_XODK_APPLICATION
        PublishWaveform(nullptr, 0);
#endif
      }
    }
    const auto seek = p.m_seek.exchange(-1);
    if (seek >= 0)
    {
      const int64_t target = seek * p.m_rate / 1000;
      const bool moved =
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
          m_decoder->audio ? m_decoder->audio->Seek(target) :
#endif
          drmp3_seek_to_pcm_frame(&mp3, target);
      if (moved)
      {
        XboxClearAudio(p.m_audioDevice);
        cursor = target;
        ended = false;
      }
    }
    const int queued = XboxQueuedBytes(p.m_audioDevice) / (2 * sizeof(float));
    if (ended && !queued) break;
    if (paused || ended || queued >= p.m_rate / 16)
    {
      SDL_Delay(5);
      continue;
    }
    const int frames =
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
        m_decoder->audio ? m_decoder->audio->Read(pcm.data(), pcm.size() / 2) :
#endif
        static_cast<int>(drmp3_read_pcm_frames_f32(&mp3, pcm.size() / 2, pcm.data()));
    if (frames < 0) return false;
    if (!frames)
    {
      ended = true;
#ifdef XODK
      SDL_FlushAudioStream(p.m_audioDevice);
#endif
      continue;
    }
    if (m_decoder->channels == 1)
      for (size_t i = frames; i-- > 0;)
        pcm[i * 2 + 1] = pcm[i * 2] = pcm[i];
    float peaks[2]{};
    const float gain = p.m_muted ? 0 : p.m_volume.load();
    for (size_t i = 0; i < frames * 2; ++i)
    {
      pcm[i] *= gain;
      peaks[i % 2] = std::max(peaks[i % 2], std::abs(pcm[i]));
    }
#ifdef KODI_XODK_APPLICATION
    PublishWaveform(pcm.data(), frames);
#endif
    const auto quantize = [](float v) { return static_cast<unsigned>(65535 * std::min(1.0f, v)); };
    levels = quantize(peaks[0]) | (quantize(peaks[1]) << 16);
#ifdef XODK
    if (!SDL_PutAudioStreamData(p.m_audioDevice, pcm.data(), frames * 2 * sizeof(float))) return false;
#else
    if (SDL_QueueAudio(p.m_audioDevice, pcm.data(), frames * 2 * sizeof(float))) return false;
#endif
    cursor += frames;
    CDataCacheCore::GetInstance().SetPlayTimes(0, (cursor - queued) * 1000 / p.m_rate, 0,
                                              static_cast<int64_t>(p.m_duration * 1000));
  }
  levels = 0;
#ifdef KODI_XODK_APPLICATION
  PublishWaveform(nullptr, 0);
#endif
  CLog::Log(LOGINFO, "Xbox {} playback finished at PCM frame {}", CodecName(), cursor);
  return true;
}
