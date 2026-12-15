// SPDX-License-Identifier: GPL-2.0-or-later
#include "StagedTree.h"

#include "XisoImage.h"
#include "utils/log.h"

#include <algorithm>
#include <stdexcept>
#include <windows.h>
#include <xodk/crypto/hash.hpp>

namespace KODI::Xbox
{
namespace
{
struct Handle
{
  HANDLE file;
  ~Handle() { if (file != INVALID_HANDLE_VALUE) CloseHandle(file); }
};

bool ClearScratch(const std::string& path)
{
  WIN32_FIND_DATA item{};
  auto search = FindFirstFileA((path + "\\*").c_str(), &item);
  if (search != INVALID_HANDLE_VALUE)
  {
    bool ok = true;
    do
    {
      std::string name(item.cFileName);
      if (name == "." || name == "..")
        continue;
      const auto full = path + "\\" + name;
      if (!Disc::SafeName(name) || full.size() > 250 ||
          !(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ? ClearScratch(full)
                                                             : DeleteFileA(full.c_str()) != FALSE))
      {
        ok = false;
        break;
      }
    } while (FindNextFileA(search, &item));
    FindClose(search);
    if (!ok)
      return false;
  }
  return RemoveDirectoryA(path.c_str()) != FALSE;
}
} // namespace

StagedTree::StagedTree(const std::string& destination)
  : m_target(destination)
{
  if (destination.size() < 4 || destination.substr(1, 2) != ":\\" ||
      std::string("EFG").find(destination[0]) == std::string::npos)
    throw std::runtime_error("Choose an E, F or G drive destination.");
  m_temp = destination.substr(0, 3) + "KodiStage-" + std::to_string(GetTickCount());
  if (!CreateDirectoryA(m_temp.c_str(), nullptr))
    throw std::runtime_error("Cannot create a temporary folder on the selected drive.");
}

StagedTree::~StagedTree()
{
  if (!m_temp.empty() && !ClearScratch(m_temp))
    CLog::Log(LOGWARNING, ("Could not clean up staging folder " + m_temp).c_str());
}

std::string StagedTree::File(const std::string& relative) const
{
  if (relative.size() + std::max(m_target.size(), m_temp.size()) + 1 > 250)
    throw std::runtime_error("Destination path too long.");
  size_t start = 0;
  for (;;)
  {
    const auto end = relative.find('\\', start);
    if (!Disc::SafeName(relative.substr(start, end - start)))
      throw std::runtime_error("Unsafe file name.");
    if (end == relative.npos)
      break;
    start = end + 1;
  }
  return m_temp + "\\" + relative;
}

void StagedTree::Folder(const std::string& relative)
{
  if (!CreateDirectoryA(File(relative).c_str(), nullptr))
    throw std::runtime_error("Could not create a new folder.");
}

std::string StagedTree::Copy(const std::string& relative, uint64_t size,
                             const std::function<void(uint64_t, void*, size_t)>& read,
                             const std::atomic<bool>& cancel,
                             const std::function<void(size_t)>& progress)
{
  namespace hash = xodk::crypto::hash;
  const auto path = File(relative);
  if (m_buffer.empty())
    m_buffer.resize(64 * 1024);
  hash::SHA256Hash digest;
  {
    Handle output{CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (output.file == INVALID_HANDLE_VALUE)
      throw std::runtime_error("Failed to create a new file.");
    for (uint64_t offset = 0; offset < size;)
    {
      if (cancel)
        throw std::runtime_error("Copy canceled.");
      const size_t n = static_cast<size_t>(std::min<uint64_t>(size - offset, m_buffer.size()));
      read(offset, m_buffer.data(), n);
      DWORD written{};
      if (!WriteFile(output.file, m_buffer.data(), n, &written, nullptr) || written != n)
        throw std::runtime_error("Write failed. Check free space.");
      digest.AddBytes(std::as_bytes(std::span(m_buffer.data(), n)));
      offset += n;
      progress(n);
    }
  }
  hash::SHA256Digest actual{};
  if (hash::HashFileSHA256(path.c_str(), &actual) != hash::Result::SUCCESS ||
      actual != digest.FinishDigest())
    throw std::runtime_error("A copied file failed verification.");
  return hash::FormatDigestHex(actual);
}

void StagedTree::Commit()
{
  if (m_temp.empty() || !MoveFileA(m_temp.c_str(), m_target.c_str()))
    throw std::runtime_error("Could not publish the folder. Check for a name conflict.");
  m_temp.clear();
}
} // namespace KODI::Xbox
