// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "XboxFFmpegIO.h"
#include <algorithm>

// Stream WMA v2 and native FLAC through Kodi file I/O.
// Frames can be larger than the music player's output block. Keep the
// unconsumed part of one decoded frame between calls.
class CXboxFFmpegAudio
{
public:
  ~CXboxFFmpegAudio()
  {
    av_frame_free(&m_frame);
    av_packet_free(&m_packet);
    avcodec_free_context(&m_codec);
    avformat_close_input(&m_format);
    if (m_io) av_freep(&m_io->buffer);
    avio_context_free(&m_io);
  }

  bool Open(XFILE::CFile& file, bool flac, int& rate, double& duration)
  {
    m_format = avformat_alloc_context();
    m_packet = av_packet_alloc();
    m_frame = av_frame_alloc();
    if (!m_format || !m_packet || !m_frame) return false;
    constexpr int bufferSize = 32768;
    auto* buffer = static_cast<uint8_t*>(av_malloc(bufferSize));
    if (!buffer) return false;
    m_io = avio_alloc_context(buffer, bufferSize, 0, &file, XboxFFmpeg::Read, nullptr, XboxFFmpeg::Seek);
    if (!m_io)
    {
      av_free(buffer);
      return false;
    }
    m_format->pb = m_io;
    m_format->flags |= AVFMT_FLAG_CUSTOM_IO;
    if (avformat_open_input(&m_format, nullptr, av_find_input_format(flac ? "flac" : "asf"), nullptr) < 0)
      return false;
    // The native FLAC demuxer creates its audio stream first. Its decoder
    // reads the channel count and rate from STREAMINFO when opened.
    m_index = flac && m_format->nb_streams > 0 ? 0 :
        av_find_best_stream(m_format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (m_index < 0 || !XboxFFmpeg::OpenDecoder(m_format->streams[m_index], flac ? AV_CODEC_ID_FLAC : AV_CODEC_ID_WMAV2, m_codec))
      return false;
    if ((flac ? (m_codec->sample_fmt != AV_SAMPLE_FMT_S16 && m_codec->sample_fmt != AV_SAMPLE_FMT_S32)
              : m_codec->sample_fmt != AV_SAMPLE_FMT_FLTP) || m_codec->ch_layout.nb_channels < 1 ||
        m_codec->ch_layout.nb_channels > 2 || m_codec->sample_rate <= 0)
      return false;
    rate = m_codec->sample_rate;
    const AVStream* stream = m_format->streams[m_index];
    if (stream->duration > 0)
      duration = stream->duration * av_q2d(stream->time_base);
    else if (m_format->duration > 0)
      duration = double(m_format->duration) / AV_TIME_BASE;
    return true;
  }

  bool Seek(int64_t sample)
  {
    const auto* stream = m_format->streams[m_index];
    int64_t timestamp = av_rescale_q(sample, {1, m_codec->sample_rate}, stream->time_base);
    if (stream->start_time != AV_NOPTS_VALUE) timestamp += stream->start_time;
    if (av_seek_frame(m_format, m_index, timestamp, AVSEEK_FLAG_BACKWARD) < 0) return false;
    avcodec_flush_buffers(m_codec);
    av_frame_unref(m_frame);
    av_packet_unref(m_packet);
    m_offset = 0;
    m_skipUntil = timestamp;
    return true;
  }

  int Read(float* pcm, int capacity)
  {
    while (m_offset >= m_frame->nb_samples)
    {
      av_frame_unref(m_frame);
      int rc = avcodec_receive_frame(m_codec, m_frame);
      if (rc == AVERROR_EOF) return 0;
      if (rc == AVERROR(EAGAIN))
      {
        do
        {
          av_packet_unref(m_packet);
          rc = av_read_frame(m_format, m_packet);
        } while (rc == 0 && m_packet->stream_index != m_index);
        if (rc < 0 && rc != AVERROR_EOF) return -1;
        if (avcodec_send_packet(m_codec, rc == AVERROR_EOF ? nullptr : m_packet) < 0) return -1;
        continue;
      }
      if (rc < 0 || m_frame->format != m_codec->sample_fmt ||
          m_frame->ch_layout.nb_channels != m_codec->ch_layout.nb_channels ||
          m_frame->sample_rate != m_codec->sample_rate) return -1;
      m_offset = 0;
      if (m_skipUntil != AV_NOPTS_VALUE)
      {
        if (m_frame->best_effort_timestamp != AV_NOPTS_VALUE && m_frame->best_effort_timestamp < m_skipUntil)
        {
          const auto skip = av_rescale_q(m_skipUntil - m_frame->best_effort_timestamp,
              m_format->streams[m_index]->time_base, {1, m_codec->sample_rate});
          m_offset = static_cast<int>(std::min<int64_t>(m_frame->nb_samples, skip));
          if (m_offset == m_frame->nb_samples) continue;
        }
        m_skipUntil = AV_NOPTS_VALUE;
      }
    }
    const int count = std::min(capacity, m_frame->nb_samples - m_offset);
    const int channels = m_frame->ch_layout.nb_channels;
    if (m_frame->format == AV_SAMPLE_FMT_FLTP)
    {
      const auto* left = reinterpret_cast<const float*>(m_frame->extended_data[0]) + m_offset;
      const auto* right = channels == 2
          ? reinterpret_cast<const float*>(m_frame->extended_data[1]) + m_offset : left;
      for (int i = 0; i < count; ++i)
      {
        pcm[2*i] = left[i];
        pcm[2*i+1] = right[i];
      }
    }
    else
    {
      const auto convert = [&](auto* input, float scale) {
        input += m_offset * channels;
        for (int i = 0; i < count; ++i, input += channels)
        {
          pcm[2*i] = input[0] * scale;
          pcm[2*i+1] = input[channels-1] * scale;
        }
      };
      if (m_frame->format == AV_SAMPLE_FMT_S16)
        convert(reinterpret_cast<const int16_t*>(m_frame->data[0]), 1.0f / 32768);
      else
        convert(reinterpret_cast<const int32_t*>(m_frame->data[0]), 1.0f / 2147483648.0f);
    }
    m_offset += count;
    return count;
  }

private:
  AVFormatContext* m_format{};
  AVIOContext* m_io{};
  AVCodecContext* m_codec{};
  AVPacket* m_packet{};
  AVFrame* m_frame{};
  int m_index{-1}, m_offset{};
  int64_t m_skipUntil{AV_NOPTS_VALUE};
};
