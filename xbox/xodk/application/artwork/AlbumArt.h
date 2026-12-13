// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
class CMusicDatabase;
// Returns false on a service failure so the scanner can defer the remaining lookups.
bool FindXboxAlbumCover(CMusicDatabase& db, int id);
