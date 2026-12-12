// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "filesystem/IDirectory.h"

namespace XFILE
{
class CXboxSoundtrackDirectory : public IDirectory
{
public:
  static constexpr char Root[] = "soundtracks://albums/";
  static bool HasAlbums();
  bool GetDirectory(const CURL& url, CFileItemList& items) override;
  DIR_CACHE_TYPE GetCacheType(const CURL&) const override { return DIR_CACHE_NEVER; }
};
}
