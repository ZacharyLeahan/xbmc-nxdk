// SPDX-License-Identifier: GPL-2.0-or-later
#include "Xbins.h"

#include "AddonUI.h"
#include "AtomicFile.h"
#include "StagedTree.h"
#include "StorageBudget.h"
#include "filesystem/File.h"

#include <algorithm>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string_view>

#include <nlohmann/json.hpp>
#include <windows.h>
#include <xodk/crypto/hash.hpp>
#include <xodk/network/tls.hpp>
#include <xodk/runtime/files/zip.hpp>
#include <zlib.h>

namespace KODI::Xbox::Xbins
{
namespace
{
namespace hash = xodk::crypto::hash;
namespace tls = xodk::network::tls;
using XFILE::CFile;
constexpr char title[] = "Xbins • Apps and emulators";
#include "XbinsCatalog.inc"

struct Match
{
  const Package& package;
  Status status{Status::Missing};
  std::string path;
  std::string reported;
  bool eligible{}, restore{};
};

using Json = nlohmann::json;
std::mutex operation;
constexpr char launcher[] = "\\default.xbe";
constexpr char backup[] = "\\XbinsPrevious.bak";

bool Matches(const std::string& path, const char* sha)
{
  hash::SHA256Digest digest{};
  return hash::HashFileSHA256(path.c_str(), &digest) == hash::Result::SUCCESS &&
         hash::FormatDigestHex(digest) == sha;
}

std::string Notes(const Package& p, const std::string& folder)
{
  auto name = Normalize(p.name);
  if (name == "dvd2xbox")
  {
    CFile notes;
    char data[96];
    if (notes.Open(folder + "\\dvd2xbox.nfo"))
    {
      auto n = notes.Read(data, sizeof(data));
      if (n > 0 && std::string(data, n).find("\nv0.6.6\r") != std::string::npos)
        return "0.6.6";
    }
    return {};
  }
  if (name == "wonderswanx")
    name = "oswan";
  if (name == "bluemsxbox")
    name = "bluemsx";
  for (const char* prefix : {"\\Latest-", "\\Latest_"})
  {
    CFile file;
    if (!file.Open(folder + prefix + name + ".txt"))
      continue;
    char line[192];
    auto bytes = file.Read(line, sizeof(line));
    if (bytes > 0)
      return ReportedVersion(p, std::string(line, bytes));
  }
  return {};
}

void Scan(std::vector<Match>& list, const std::atomic<bool>& cancel, std::atomic<int>& percent)
{
  auto buffer = std::make_unique<unsigned char[]>(65536);
  unsigned step = 0;
  for (char drive : std::string("FGE"))
  {
    for (const auto& root : {"\\Apps\\", "\\Applications\\", "\\Emulators\\",
                             "\\Apps\\Xbmc-Emustation\\emustation\\emulators\\"})
    {
      const bool station = std::string_view(root).find("Emustation") != std::string_view::npos;
      const auto parent = std::string(1, drive) + ":" + root;
      WIN32_FIND_DATA data{};
      auto it = FindFirstFileA((parent + "*").c_str(), &data);
      percent = 100 * step++ / 12;
      if (it == INVALID_HANDLE_VALUE)
        continue;
      do
      {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
          continue;
        const auto folder = parent + data.cFileName;
        CFile file;
        if (!file.Open(folder + "\\default.xbe"))
          continue;
        const auto size = file.GetLength();
        const auto name = Normalize(data.cFileName);
        bool candidate = false;
        for (auto& item : list)
        {
          const auto& p = item.package;
          candidate |= size == p.size || size == p.oldSize;
          if (item.status == Status::Missing && Alias(p, name, station))
          {
            item.path = folder;
            item.reported = Notes(p, folder);
            item.status = (EarlierMajor(item.reported, p.version) ||
                           (item.reported == "0.6.6" && std::string_view(p.version) == "0.7.8"))
                              ? Status::ReportedUpdate
                              : Status::Review;
          }
        }
        if (!candidate || size <= 0)
          continue;

        uint32_t crc = 0, payload = 0;
        int64_t left = size;
        while (left && !cancel)
        {
          const auto n = file.Read(buffer.get(), std::min<int64_t>(left, 65536));
          if (n <= 0)
            break;
          crc = crc32(crc, buffer.get(), n);
          const auto skip = std::clamp<int64_t>(4096 - (size - left), 0, n);
          payload = crc32(payload, buffer.get() + skip, n - skip);
          left -= n;
        }
        if (!left)
          for (auto& item : list)
          {
            auto result = Identify(item.package, size, crc);
            if (SamePayload(item.package, size, payload) && Alias(item.package, name, station))
              result = Status::Current;
            if (result < item.status)
            {
              item.status = result;
              item.reported.clear();
              item.path = folder;
            }
          }
      } while (!cancel && FindNextFileA(it, &data));
      FindClose(it);
      if (cancel)
        return;
    }
  }
  for (auto& m : list)
  {
    const auto& p = m.package;
    if (!p.before || m.path.empty())
      continue;
    // Never modify a dashboard, custom route or Emustation-managed folder.
    const auto root = m.path.substr(2, m.path.rfind('\\') - 2);
    const bool app = std::string_view(p.system) == "App";
    if (!(app ? root == "\\Apps" || root == "\\Applications" : root == "\\Emulators") ||
        !Alias(p, Normalize(m.path.substr(m.path.rfind('\\') + 1)), false))
      continue;
    const auto previous = m.path + backup;
    const bool saved = CFile::Exists(previous) && Matches(previous, p.before);
    m.eligible = m.status == Status::Update && (!CFile::Exists(previous) || saved) &&
                 Matches(m.path + launcher, p.before);
    m.restore = m.status == Status::Current && saved && Matches(m.path + launcher, p.after);
  }
  percent = 100;
}

void Download(const Package& p,
              const std::string& folder,
              const std::atomic<bool>& cancel,
              std::atomic<int>& percent)
{
  const std::string file = std::string(p.asset) + ".zip";
  const auto target = folder + "\\" + file;
  hash::SHA256Digest expected{};
  if (!hash::ParseDigestHex(p.sha, &expected))
    throw std::runtime_error("Invalid catalog digest.");
  if (CFile::Exists(target))
  {
    hash::SHA256Digest digest{};
    if (hash::HashFileSHA256(target.c_str(), &digest) == hash::Result::SUCCESS &&
        digest == expected)
      return;
    throw std::runtime_error("Another file with this name exists. Move it before downloading.");
  }
  if (!StorageBudget::ForPath(folder.substr(0, 3)).Reserve(p.bytes + 1024 * 1024))
    throw std::runtime_error("Choose a drive with more free space.");

  StagedTree stage(target);
  auto path = stage.Path() + "\\" + file;
  tls::CertificateAuthorities ca;
  auto rc = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
  if (rc == tls::Result::FILE_UNREADABLE)
    rc = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  tls::ClientSettings settings;
  settings.authorities = &ca;
  settings.timeout = std::chrono::seconds(20);
  tls::DownloadSettings options{};
  options.expectedSHA256 = &expected;
  options.reportProgress = [&](uint64_t count, uint64_t)
  {
    percent = static_cast<int>(100 * count / p.bytes);
    return !cancel && count <= p.bytes;
  };
  const auto url =
      std::string("https://api.skept.nl/v1/skeps/ogxbox/archive/files/") + p.id + "?rev=" + p.sha;
  rc = tls::DownloadFileOverHttps(url.c_str(), settings, options, path.c_str());
  if (cancel)
    return;
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(std::string(tls::DescribeResult(rc)) + ". Try again later.");
  struct __stat64 st{};
  if (CFile::Stat(path, &st) || st.st_size != p.bytes)
    throw std::runtime_error("Incomplete archive.");
  CreateDirectoryA(folder.c_str(), nullptr);
  if (!MoveFileA(path.c_str(), target.c_str()))
    throw std::runtime_error("Could not save the verified ZIP. Check the destination folder.");
}

std::vector<Match> Audit(const std::atomic<bool>& cancel, std::atomic<int>& percent)
{
  std::vector<Match> list;
  for (const auto& package : catalog)
    list.push_back({package, Status::Missing, {}, {}});
  Scan(list, cancel, percent);
  return list;
}

void CopyVerified(const std::string& source,
                  const std::string& target,
                  uint32_t size,
                  const char* sha,
                  bool replace,
                  const std::atomic<bool>& cancel)
{
  StagedTree stage(target);
  CFile in;
  if (!in.Open(source) || in.GetLength() != size)
    throw std::runtime_error("Source file changed.");
  auto actual = stage.Copy(
      "launcher.tmp", size,
      [&](uint64_t, void* data, size_t count)
      {
        if (in.Read(data, count) != static_cast<ssize_t>(count))
          throw std::runtime_error("Could not read launcher.");
      },
      cancel, [](size_t) {});
  const auto file = stage.Path() + "\\launcher.tmp";
  if (actual != sha || cancel ||
      !(replace ? AtomicFile::Replace(file, target)
                : MoveFileA(file.c_str(), target.c_str()) != FALSE))
    throw std::runtime_error("Could not verify or publish the launcher copy.");
}

void Apply(const Match& m, bool undo, const std::atomic<bool>& cancel, std::atomic<int>& percent)
{
  const auto& p = m.package;
  const auto exe = m.path + launcher, saved = m.path + backup;
  const auto drive = m.path.substr(0, 3);
  auto space = StorageBudget::ForPath(drive);
  if (!space.Reserve(p.oldSize) || !space.Reserve(1024 * 1024) ||
      (!undo && (!space.Reserve(p.size) || !space.Reserve(p.bytes))))
    throw std::runtime_error("Insufficient room for download, backup and staging.");
  if (undo)
  {
    if (!m.restore || !Matches(exe, p.after) || !Matches(saved, p.before))
      throw std::runtime_error("Installation or backup changed. Scan again.");
    CopyVerified(saved, exe, p.oldSize, p.before, true, cancel);
    if (!Matches(exe, p.before))
      throw std::runtime_error("Restored launcher did not verify. Backup retained.");
    return;
  }
  if (!m.eligible || !Matches(exe, p.before))
    throw std::runtime_error("Installation changed. Scan again.");
  auto folder = drive + "Xbins";
  Download(p, folder, cancel, percent);
  if (cancel)
    return;
  namespace zip = xodk::runtime::files::zip;
  zip::Reader reader;
  auto archive = folder + "\\" + p.asset + ".zip";
  if (zip::Reader::OpenFile(archive.c_str(), &reader) != zip::Result::SUCCESS)
    throw std::runtime_error("Cannot open the verified ZIP.");
  std::string data;
  data.reserve(p.size);
  auto rc = reader.ReadEntryInChunks(p.entry,
                                     [&](std::span<const std::byte> bytes)
                                     {
                                       if (cancel || bytes.size() > p.size - data.size())
                                         return false;
                                       data.append(reinterpret_cast<const char*>(bytes.data()),
                                                   bytes.size());
                                       return true;
                                     });
  if (cancel)
    return;
  if (rc != zip::Result::SUCCESS || data.size() != p.size ||
      hash::FormatDigestHex(hash::HashBytesSHA256(data)) != p.after)
    throw std::runtime_error("Launcher does not match the reviewed release.");
  if (!CFile::Exists(saved))
    CopyVerified(exe, saved, p.oldSize, p.before, false, cancel);
  if (cancel)
    return;
  if (!Matches(saved, p.before) || !Matches(exe, p.before))
    throw std::runtime_error("Backup or installed version changed. Nothing replaced.");
  if (!AtomicFile::WriteAtomic(exe, data))
    throw std::runtime_error("Could not replace launcher. Backup retained.");
  if (!Matches(exe, p.after))
  {
    const std::atomic<bool> finish{false};
    CopyVerified(saved, exe, p.oldSize, p.before, true, finish);
    if (!Matches(exe, p.before))
      throw std::runtime_error("Recovery failed. Backup retained.");
    throw std::runtime_error("Verification failed. Previous launcher restored.");
  }
}

std::string Plan(const std::vector<Match>& list, bool undo)
{
  std::string changes;
  for (const auto& m : list)
    if (undo ? m.restore : m.eligible)
      changes += m.path + "|" + m.package.before + "|" + m.package.after + "\n";
  if (changes.empty())
    return {};
  return hash::FormatDigestHex(hash::HashBytesSHA256((undo ? "restore:" : "upgrade:") + changes));
}

Json Batch(const std::vector<Match>& list,
           bool undo,
           const std::atomic<bool>& cancel,
           std::atomic<int>& percent)
{
  Json result = {{"verified", Json::array()}, {"errors", Json::array()}};
  for (const auto& m : list)
  {
    if (cancel)
      break;
    if (!(undo ? m.restore : m.eligible))
      continue;
    try
    {
      Apply(m, undo, cancel, percent);
      if (Matches(m.path + launcher, undo ? m.package.before : m.package.after))
        result["verified"].push_back(m.path);
      else if (!cancel)
        throw std::runtime_error("Post-operation check failed.");
    }
    catch (const std::exception& e)
    {
      result["errors"].push_back({{"path", m.path}, {"reason", e.what()}});
      break;
    }
  }
  result["cancelled"] = cancel.load();
  return result;
}

const char* labels[] = {"Matches Xbins", "Updates", "Possible updates", "Check version", "Missing"};

Json Report(const std::vector<Match>& list)
{
  Json rows = Json::array();
  for (const auto& m : list)
  {
    const auto& p = m.package;
    auto version = m.status == Status::Update    ? p.oldVersion
                   : m.status == Status::Current ? p.version
                                                 : "";
    rows.push_back({{"name", p.name},
                    {"type", std::string_view(p.system) == "App" ? "app" : "emulator"},
                    {"catalog", p.version},
                    {"installed", version},
                    {"notes_version", m.reported},
                    {"status", labels[int(m.status)]},
                    {"folder", m.path},
                    {"eligible", m.eligible},
                    {"can_restore", m.restore}});
  }
  return {{"items", rows},
          {"upgrade_plan", Plan(list, false)},
          {"rollback_plan", Plan(list, true)},
          {"scope",
           "Curated Xbins snapshot. Only eligible launchers can be replaced. Notes are hints."}};
}

std::unique_lock<std::mutex> Exclusive()
{
  std::unique_lock<std::mutex> guard(operation, std::try_to_lock);
  if (!guard)
    throw std::runtime_error("Xbins is busy. Try again after the current operation.");
  return guard;
}
} // namespace

Json Tool(const Json& args)
{
  static std::mutex jobs;
  static std::shared_future<Json> job;
  static std::string id;
  std::lock_guard<std::mutex> lock(jobs);
  const auto action = args.at("action").get<std::string>();
  if (action == "status")
  {
    if (!job.valid() || args.at("job_id") != id)
      throw -32602;
    if (job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return {{"state", "running"}, {"job_id", id}};
    return job.get();
  }
  bool audit = action == "audit", undo = action == "rollback";
  if (!audit && !undo && action != "upgrade_all")
    throw -32602;
  auto plan = args.value("plan", std::string{});
  if (!audit && (plan.size() != 64 || args.value("confirm", false) != true))
    throw std::runtime_error("Audit first. Confirm the exact plan with the user.");
  if (job.valid() && job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    throw std::runtime_error("A job is already running. Poll its status.");
  id = std::to_string(GetTickCount());
  job = std::async(std::launch::async,
                   [audit, undo, plan]() -> Json
                   {
                     try
                     {
                       auto guard = Exclusive();
                       std::atomic<bool> cancel{false};
                       std::atomic<int> progress{0};
                       auto list = Audit(cancel, progress);
                       if (audit)
                         return {{"state", "complete"}, {"audit", Report(list)}};
                       if (Plan(list, undo) != plan)
                         throw std::runtime_error("Plan changed. Audit again.");
                       auto result = Batch(list, undo, cancel, progress);
                       result["state"] = result["errors"].empty() ? "complete" : "stopped";
                       return result;
                     }
                     catch (const std::exception& e)
                     {
                       return {{"state", "failed"}, {"reason", e.what()}};
                     }
                   })
            .share();
  return {{"state", "running"}, {"job_id", id}};
}

void Browse()
{
  using namespace AddonUI;
  int active = 0;
  for (;;)
  {
    std::vector<Match> list;
    if (!Run(title, "Auditing apps and emulators on F, G and E…",
             [&](const auto& cancel, auto& progress)
             {
               auto guard = Exclusive();
               list = Audit(cancel, progress);
             }))
      return;
    const Status groups[] = {Status::Update, Status::ReportedUpdate, Status::Missing,
                             Status::Review, Status::Current};
    std::vector<std::string> categories{"Check for updates"};
    for (auto group : groups)
      categories.push_back(
          std::string(labels[int(group)]) + "  (" +
          std::to_string(std::count_if(list.begin(), list.end(),
                                       [group](const auto& m) { return m.status == group; })) +
          ")");
    for (bool undo : {false, true})
      categories.push_back(
          std::string(undo ? "Restore backups" : "Upgrade all") + "  (" +
          std::to_string(std::count_if(list.begin(), list.end(), [undo](const auto& m)
                                       { return undo ? m.restore : m.eligible; })) +
          ")");
    if (!active)
      active = 1;
    while ((active = Choose(title, categories, active)) >= 0)
    {
      if (!active)
        break;
      if (active >= 6)
      {
        const bool undo = active == 7;
        std::string names;
        for (const auto& m : list)
          if (undo ? m.restore : m.eligible)
            names += (names.empty() ? std::string{} : ", ") + m.package.name + " " +
                     (undo ? m.package.oldVersion : m.package.version);
        if (names.empty())
        {
          Notice(title, undo ? "No matching backups to restore."
                             : "No verified upgrade recipes for installed builds. Possible updates "
                               "and custom builds are excluded.");
          continue;
        }
        if (Choose(categories[active],
                   {"Cancel", std::string(undo ? "Restore " : "Back up and upgrade ") + names}) !=
            1)
          continue;
        Json result;
        if (Run(title, names,
                [&](const auto& cancel, auto& progress)
                {
                  auto guard = Exclusive();
                  auto current = Audit(cancel, progress);
                  if (cancel)
                    return;
                  if (Plan(current, undo) != Plan(list, undo))
                    throw std::runtime_error("Plan changed. Scan again.");
                  result = Batch(current, undo, cancel, progress);
                }))
        {
          std::string text = std::to_string(result["verified"].size()) + " verified.";
          if (!result["errors"].empty())
            text += " Stopped. " + result["errors"][0]["reason"].get<std::string>();
          Notice(title, text);
        }
        active = 1;
        break;
      }
      std::vector<std::string> rows;
      std::vector<const Match*> matches;
      for (const auto& item : list)
        if (item.status == groups[active - 1])
        {
          const auto& p = item.package;
          matches.push_back(&item);
          rows.push_back(std::string(p.name) + "  •  " + p.system + "  •  " +
                         (item.status == Status::Update ? std::string(p.oldVersion) + " to "
                          : item.status == Status::ReportedUpdate ? item.reported + " to "
                                                                  : "") +
                         p.version);
        }
      if (rows.empty())
      {
        Notice(title, "No packages in this group for this Xbins catalog.");
        continue;
      }
      int selected = 0;
      while ((selected = Choose(categories[active], rows, selected)) >= 0)
      {
        const auto& match = *matches[selected];
        const auto& p = match.package;
        std::vector<std::string> details;
        std::vector<std::string> folders;
        if (!match.path.empty())
          details.push_back(match.path);
        if (!match.reported.empty())
          details.push_back("Release notes say v" + match.reported + ". Build unverified.");
        else if (match.status == Status::Review)
          details.emplace_back("Unknown build. It may already be newer.");
        details.emplace_back("ZIP only. Installed files and saves stay in place.");
        const int first = static_cast<int>(details.size());
        for (char drive : std::string("FGE"))
        {
          const std::string root = std::string(1, drive) + ":\\";
          if (GetFileAttributesA(root.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
          folders.push_back(root + "Xbins");
          details.push_back("Download to " + folders.back() + "  (" +
                            std::to_string((p.bytes + 1023) / 1024) + " KB)");
        }
        if (folders.empty())
        {
          Notice(title, "No download drive is available.");
          continue;
        }
        const int choice = Choose(std::string(p.asset) + ".zip", details, first);
        if (choice < first)
          continue;
        const auto& folder = folders.at(choice - first);
        if (Run(title, std::string("Downloading and verifying ") + p.asset + ".zip",
                [&](const auto& cancel, auto& progress)
                {
                  auto guard = Exclusive();
                  Download(p, folder, cancel, progress);
                }))
          Notice(title, "SHA-256 verified. Saved to " + folder + "\\" + p.asset + ".zip");
      }
    }
    if (active < 0)
      return;
  }
}
} // namespace KODI::Xbox::Xbins
