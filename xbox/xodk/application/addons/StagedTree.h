// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace KODI::Xbox
{
// Owned scratch directory on the destination volume. Never adopts an
// existing directory. Only a completed tree can be renamed into place.
class StagedTree
{
public:
  explicit StagedTree(const std::string& destination);
  ~StagedTree();
  StagedTree(const StagedTree&) = delete;
  StagedTree& operator=(const StagedTree&) = delete;

  void Folder(const std::string& relative);
  // Returns the SHA-256 of the verified copy, in hexadecimal.
  std::string Copy(const std::string& relative, uint64_t size,
                   const std::function<void(uint64_t, void*, size_t)>& read,
                   const std::atomic<bool>& cancel,
                   const std::function<void(size_t)>& progress);
  void Commit();
  const std::string& Path() const { return m_temp; }

private:
  std::string File(const std::string& relative) const;
  std::string m_target, m_temp;
  std::vector<unsigned char> m_buffer;
};
} // namespace KODI::Xbox
