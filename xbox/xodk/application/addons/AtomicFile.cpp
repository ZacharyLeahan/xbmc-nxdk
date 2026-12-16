// SPDX-License-Identifier: GPL-2.0-or-later
#include "AtomicFile.h"

#include "filesystem/File.h"
#include "runtime/kernel/kernel.h"

#include <atomic>
#include <cstdint>
#include <windows.h>

namespace KODI::Xbox::AtomicFile
{
Temporary::~Temporary()
{
  if (!path.empty())
    XFILE::CFile::Delete(path);
}

// The SDK's C rename removes an existing destination first. Request FATX replacement
// in one kernel call so the old file survives failure and readers see complete data.
bool Replace(const std::string& staged, const std::string& destination)
{
  HANDLE file =
      CreateFileA(staged.c_str(), DELETE | SYNCHRONIZE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  FILE_RENAME_INFORMATION info{};
  info.ReplaceIfExists = TRUE;
  info.RootDirectory = ObDosDevicesDirectory();
  RtlInitAnsiString(&info.FileName, destination.c_str());
  IO_STATUS_BLOCK status{};
  bool ok =
      NT_SUCCESS(NtSetInformationFile(file, &status, &info, sizeof(info), FileRenameInformation));
  CloseHandle(file);
  return ok;
}

bool WriteAtomic(const std::string& dest, const std::string& data)
{
  const auto slash = dest.find_last_of("\\/");
  if (slash == std::string::npos || data.size() > UINT32_MAX)
    return false;
  // Never truncate a pre-existing .tmp file. Reserve a short sibling for
  // this write and let the guard own it only after exclusive creation.
  static std::atomic<unsigned> sequence{0};
  const auto staged = dest.substr(0, slash + 1) + "Omega-" + std::to_string(GetTickCount()) +
                      "-" + std::to_string(sequence.fetch_add(1)) + ".tmp";
  HANDLE file = CreateFileA(staged.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  Temporary temp{staged};
  DWORD written{};
  const bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                  written == data.size();
  return CloseHandle(file) && ok && Replace(temp.path, dest);
}
} // namespace KODI::Xbox::AtomicFile
