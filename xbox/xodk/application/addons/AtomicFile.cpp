// SPDX-License-Identifier: GPL-2.0-or-later
#include "AtomicFile.h"

#include "filesystem/File.h"
#include "runtime/kernel/kernel.h"

#include <cstdio>
#include <windows.h>

namespace KODI::Xbox::AtomicFile
{
Temporary::~Temporary()
{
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
  Temporary temp{dest + ".tmp"};
  FILE* f = fopen(temp.path.c_str(), "wb");
  if (!f)
    return false;
  const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
  return fclose(f) == 0 && ok && Replace(temp.path, dest);
}
} // namespace KODI::Xbox::AtomicFile
