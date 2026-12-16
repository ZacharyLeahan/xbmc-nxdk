// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>
class CFileItem;
class CFileItemList;
namespace KODI::Xbox::NativePorts
{
// Resolve a translated profile path to its backing Xbox drive.
std::string LocalPath(const std::string& indexed);
void Discover(CFileItem& tile, const CFileItem& rom, const std::string& platform);
std::string LibraryContext();
bool CouldBeStandalone(const CFileItem& item);
void AddStandalone(CFileItemList& rows, const CFileItemList& installed,
                   bool managing = false);
void RefreshStatus(CFileItem& tile);
bool CheckForUpdates();
// The Xbox add-on browser only manages standalone catalog games. Never adopt a
// user's external installation or launch a game as a side effect of an install.
void DescribePackage(CFileItem& tile);
void ManagePackage(const CFileItem& tile);

bool PrefersPort(const CFileItem& tile);
bool RememberVersion(const CFileItem& tile, bool port);
// Returns a launch path once setup and any required ROM checks are complete.
std::string Activate(const CFileItem& tile, bool update = false);
void Launch(const std::string& launcher, const std::string& indexedPath);
} // namespace KODI::Xbox::NativePorts
