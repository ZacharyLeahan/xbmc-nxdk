/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUIViewStatePrograms.h"

#include "FileItem.h"
#include "ServiceBroker.h"
#include "filesystem/Directory.h"
#include "guilib/LocalizeStrings.h"
#include "guilib/TextureManager.h"
#include "guilib/WindowIDs.h"
#include "settings/MediaSourceSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "view/ViewState.h"
#include "utils/URIUtils.h"
#include "view/ViewStateSettings.h"

using namespace XFILE;

CGUIViewStateWindowPrograms::CGUIViewStateWindowPrograms(const CFileItemList& items) : CGUIViewState(items)
{
  if (items.GetContent() == "gameplatforms")
  {
    AddSortMethod(SortByNone, 568, LABEL_MASKS("%K", "", "%L", ""));
    SetSortMethod(SortByNone);
    // Wall, Filmstrip and List, remembered like the other sections.
    SetViewAsControl(561);
    LoadViewState(items.GetPath(), WINDOW_PROGRAMS);
    SetSortMethod(SortByNone);
    const int id = GetViewAsControl() & 0xffff;
    SetViewAsControl(id == 564 || id == 565 ? id : 561);
    return;
  }
  // Older profiles may store either a raw ID or a packed type and ID.
  auto loadProgramsView = [&] {
    LoadViewState(items.GetPath(), WINDOW_PROGRAMS);
    if (items.GetContent() == "games" &&
        (URIUtils::IsProtocol(items.GetPath(), "consoles") ||
         URIUtils::IsProtocol(items.GetPath(), "xboxgames")))
    {
      const int id = GetViewAsControl() & 0xffff;
      SetViewAsControl(id == 563 ? 563 : (id == 50 || id == 55 || id == 560 ? 50 : 562));
    }
  };
  if (items.GetPath() == "xboxgames://preview/")
  {
    // The directory has already selected the 25 most recently played titles.
    // Preserve its order even when the full library is sorted by title.
    AddSortMethod(SortByNone, 568, LABEL_MASKS("%K", "", "%L", ""));
    SetViewAsControl(562);
    loadProgramsView();
    SetSortMethod(SortByNone);
    return;
  }
  AddSortMethod(SortByLabel, 551, LABEL_MASKS("%K", "%I", "%L", ""),  // Title, Size | Foldername, empty
    CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool(CSettings::SETTING_FILELISTS_IGNORETHEWHENSORTING) ? SortAttributeIgnoreArticle : SortAttributeNone);

  const CViewState *viewState = CViewStateSettings::GetInstance().Get("programs");
  if (items.GetContent() == "games" && URIUtils::IsProtocol(items.GetPath(), "xboxgames"))
    AddSortMethod(SortByProgramCount, 567, LABEL_MASKS("%K", "%C", "%L", ""));
  SetSortMethod(viewState->m_sortDescription);
  if (URIUtils::IsProtocol(items.GetPath(), "xboxgames") || URIUtils::IsProtocol(items.GetPath(), "consoles"))
    SetViewAsControl(items.GetContent() == "games" ? 562 : 50);
  else
    SetViewAsControl(viewState->m_viewMode);
  SetSortOrder(viewState->m_sortDescription.sortOrder);

  loadProgramsView();
}

void CGUIViewStateWindowPrograms::SaveViewState()
{
  auto* defaults = m_items.GetPath() == "xboxgames://preview/" || m_items.GetContent() == "gameplatforms" ? nullptr :
                   CViewStateSettings::GetInstance().Get("programs");
  SaveViewToDb(m_items.GetPath(), WINDOW_PROGRAMS, defaults);
}

std::string CGUIViewStateWindowPrograms::GetLockType()
{
  return "programs";
}

std::string CGUIViewStateWindowPrograms::GetExtensions()
{
#ifdef _XBOX
  return ".cut|.xbe";
#else
  return ".cut";
#endif
}

VECSOURCES& CGUIViewStateWindowPrograms::GetSources()
{
#if defined(TARGET_ANDROID)
  {
    CMediaSource source;
    source.strPath = "androidapp://sources/apps/";
    source.strName = g_localizeStrings.Get(20244);
    if (CServiceBroker::GetGUI()->GetTextureManager().HasTexture("DefaultProgram.png"))
      source.m_strThumbnailImage = "DefaultProgram.png";
    source.m_iDriveType = CMediaSource::SOURCE_TYPE_LOCAL;
    source.m_ignore = true;
    m_sources.emplace_back(std::move(source));
  }
#endif

  VECSOURCES *programSources = CMediaSourceSettings::GetInstance().GetSources("programs");
  AddOrReplace(*programSources, CGUIViewState::GetSources());
  return *programSources;
}

