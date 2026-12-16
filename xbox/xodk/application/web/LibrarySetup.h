// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>
#include <vector>
namespace kodi::web
{
int RunSetupJob(const std::vector<std::string>& parameters);
void RecordSetupResult(const char* activity, unsigned saved, unsigned skipped, const std::string& message);
void RecordTvResult(const char* state, unsigned posters, unsigned shows, unsigned episodes,
                    const std::string& message);
void RecordPreviewCoverage(int games, int missing);
}
