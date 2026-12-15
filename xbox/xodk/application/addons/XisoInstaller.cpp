// SPDX-License-Identifier: GPL-2.0-or-later
#include "XisoInstaller.h"
#include "StorageBudget.h"

#include "AddonUI.h"
#include "ServiceBroker.h"
#include "StagedTree.h"
#include "XisoImage.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "platform/xbox/XodkTitle.h"
#include "platform/xbox/filesystem/SnesLibrary.h"
#include "platform/xbox/filesystem/XboxDirectory.h"
#include "storage/MediaManager.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/Variant.h"

#include <memory>
#include <windows.h>
#include <xodk/console/storage.hpp>

namespace KODI::Xbox::Disc
{
namespace
{
constexpr char title[] = "Install Xbox disc image";

std::string Pick()
{
  auto base = CSpecialProtocol::TranslatePath("special://profile/DiscImages/");
  StringUtils::Replace(base, '/', '\\');
  if (!base.empty() && base.back() != '\\')
    base += "\\";
  std::vector<std::string> images;
  WIN32_FIND_DATA entry{};
  auto handle = FindFirstFileA((base + "*.iso").c_str(), &entry);
  if (handle != INVALID_HANDLE_VALUE)
  {
    do
    {
      if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && SafeName(entry.cFileName))
        images.emplace_back(entry.cFileName);
    } while (images.size() < 64 && FindNextFileA(handle, &entry));
    FindClose(handle);
  }
  if (!images.empty())
  {
    std::sort(images.begin(), images.end());
    images.emplace_back("Browse local drives…");
    const auto pick = AddonUI::Choose(title, images);
    if (pick < 0)
      return {};
    if (static_cast<size_t>(pick + 1) < images.size())
      return base + images[pick];
  }
  VECSOURCES drives;
  CServiceBroker::GetMediaManager().GetLocalDrives(drives, false);
  std::string file;
  if (!CGUIDialogFileBrowser::ShowAndGetFile(drives, ".iso", title, file))
    return {};
  return file;
}

std::string SelectRoot()
{
  std::vector<std::string> roots;
  for (auto root : XFILE::CXboxGamesDirectory::GameRoots())
  {
    StringUtils::Replace(root, '/', '\\');
    StringUtils::TrimRight(root, "\\");
    if (root.size() < 4 || root.substr(1, 2) != ":\\")
      continue;
    root[0] = static_cast<char>(toupper(static_cast<unsigned char>(root[0])));
    if (std::string("EFG").find(root[0]) == std::string::npos ||
        !xodk::console::storage::GetDriveSpace(root.substr(0, 3).c_str()))
      continue;
    auto parts = StringUtils::Split(root.substr(3), "\\");
    if (!std::all_of(parts.begin(), parts.end(), SafeName))
      continue;
    const auto folder = Fold(parts.front());
    if (folder == "udata" || folder == "tdata" || folder == "cache")
      continue;
    roots.emplace_back(root);
  }
  if (roots.empty())
    throw std::runtime_error("Add a local Games source on E, F or G first.");
  if (roots.size() == 1)
    return roots.front();
  const int choice = AddonUI::Choose("Choose Games folder", roots);
  return choice < 0 ? "" : roots[choice];
}

void CopyDisc()
{
  const auto path = Pick();
  if (path.empty())
    return;
  auto name = URIUtils::GetFileName(path);
  URIUtils::RemoveExtension(name);
  if (!SafeName(name) || !URIUtils::IsDOSPath(path))
    throw std::runtime_error("Use a local XISO with a short FATX filename.");
  XFILE::CFile source;
  if (!source.Open(path, XFILE::READ_NO_BUFFER) || source.GetLength() <= 0)
    throw std::runtime_error("Cannot open this disc image.");

  auto read = [&](uint64_t offset, void* data, size_t count) {
    const auto position = static_cast<int64_t>(offset);
    if ((source.GetPosition() != position && source.Seek(position, SEEK_SET) != position) ||
        source.Read(data, count) != static_cast<ssize_t>(count))
      throw std::runtime_error("Could not read the disc image.");
  };
  Image image(source.GetLength(), read);
  Summary info;
  if (!AddonUI::Run(title, "Checking the disc layout…", [&](const auto& cancel, auto&) {
        info = image.Walk([&](const auto&, bool, uint64_t, uint32_t) {
          if (cancel)
            throw std::runtime_error("Inspection canceled.");
        });
      }))
    return;

  const auto root = SelectRoot();
  if (root.empty())
    return;
  const auto dest = root + "\\" + name;
  if (dest.size() + 1 + info.longest > 250)
    throw std::runtime_error("Choose a shorter folder name.");
  if (GetFileAttributesA(dest.c_str()) != INVALID_FILE_ATTRIBUTES)
    throw std::runtime_error("A folder or file with that name already exists. Nothing changed.");
  auto space = StorageBudget::ForPath(root.substr(0, 3));
  if (!space.Reserve(info.bytes) ||
      !space.Reserve((info.files + info.folders + 1ULL) * 16384 + 1048576))
    throw std::runtime_error("Not enough space for the extracted files and staging overhead.");
  if (!CGUIDialogYesNo::ShowAndGetInput(title,
      fmt::format("Extract {} files ({} KiB) to {}? Keep the original image. Only install trusted discs you own.",
                  info.files, (info.bytes + 1023) / 1024, dest)))
    return;
  std::unique_ptr<StagedTree> staged;
  if (!AddonUI::Run(title, "Copying and verifying files…", [&](const auto& cancel, auto& progress) {
        auto pending = std::make_unique<StagedTree>(dest);
        uint64_t copied = 0;
        const auto checked = image.Walk([&](const auto& file, bool folder, uint64_t at, uint32_t size) {
          if (cancel)
            throw std::runtime_error("Installation canceled.");
          if (folder)
            pending->Folder(file);
          else
            pending->Copy(file, size, [&](uint64_t offset, void* data, size_t n) {
              read(at + offset, data, n);
            }, cancel, [&](size_t n) {
              copied += n;
              progress = static_cast<int>(100 * copied / info.bytes);
            });
        });
        if (checked.bytes != info.bytes || checked.files != info.files ||
            checked.folders != info.folders || checked.launcher != info.launcher)
          throw std::runtime_error("Disc changed during installation.");
        staged = std::move(pending);
      }))
    return;
  if (!XFILE::CDirectory::Exists(root) && !XFILE::CDirectory::Create(root))
    throw std::runtime_error("Cannot create the selected Games folder.");
  staged->Commit();
  source.Close();
  XFILE::CXboxGamesDirectory::InvalidateCache();
  ClearGameCollectionSnapshot();
  if (CGUIDialogYesNo::ShowAndGetInput(title, name + " installed. Launch now and leave Kodi?"))
    if (!LaunchTitle(dest + "\\" + info.launcher))
      throw std::runtime_error("Installed, but the Xbox could not launch this title.");
}
} // namespace

void Install()
{
  try
  {
    CopyDisc();
  }
  catch (const std::exception& e)
  {
    AddonUI::Notice(title, e.what());
  }
}
} // namespace KODI::Xbox::Disc
