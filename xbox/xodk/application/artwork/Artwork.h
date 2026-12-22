// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ServiceBroker.h"
#include "dialogs/GUIDialogProgress.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "threads/Event.h"
#include "utils/Variant.h"

#include <chrono>
#include <future>
#include <thread>

#include <fmt/format.h>
#include <xodk/network/tls.hpp>

namespace XboxArtwork
{
namespace tls = xodk::network::tls;
struct Cancelled
{
};
template<class F>
auto Busy(const std::string& heading, const std::string& label, F work)
{
  CEvent done;
  auto future = std::async(std::launch::async,
                           [&]
                           {
                             struct Signal
                             {
                               CEvent& event;
                               ~Signal() { event.Set(); }
                             } signal{done};
                             return work();
                           });
  auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
      WINDOW_DIALOG_PROGRESS);
  if (progress && !done.Wait(std::chrono::milliseconds(150)))
  {
    progress->SetHeading(heading);
    progress->SetText(label);
    progress->SetCanCancel(true);
    progress->Open();
    while (!done.Wait(std::chrono::milliseconds(16)) && !progress->IsCanceled())
      progress->Progress();
    const bool cancelled = progress->IsCanceled();
    progress->Close();
    if (cancelled)
      throw Cancelled{};
  }
  return future.get();
}
class Client
{
public:
  Client()
  {
    auto rc = tls::LoadCertificateAuthorities(authorities, "Q:\\ca_bundle.pem");
    if (rc == tls::Result::FILE_UNREADABLE)
      rc = tls::LoadCertificateAuthorities(authorities, tls::DISC_CA_BUNDLE_PATH);
    if (rc != tls::Result::SUCCESS)
      throw std::runtime_error("The Xbox installation is missing its trusted certificate bundle.");
  }
  std::string Get(const std::string& url,
                  size_t limit,
                  bool image = false,
                  bool allowMissing = false)
  {
    tls::ClientSettings settings;
    settings.authorities = &authorities;
    settings.timeout = std::chrono::seconds(15);
    tls::HttpResponse response{};
    const tls::HttpHeader accept[] = {
        {"Accept", image ? "image/jpeg" : "application/json"},
        {"User-Agent", "KodiOmegaXbox/1.0 (https://github.com/ZacharyLeahan/xbmc-nxdk)"}};
    tls::HttpRequestOptions options{};
    options.headers = accept;
    // MusicBrainz sheds load with 503 and asks for a retry a second later.
    // Wait a little longer each time before giving up.
    for (int attempt = 0;; ++attempt)
    {
      response = {};
      auto rc = tls::HttpsGet(url.c_str(), settings, options, &response, limit);
      if (rc != tls::Result::SUCCESS)
        throw std::runtime_error(tls::DescribeResult(rc));
      if ((response.status != 503 && response.status != 429) || attempt == 3)
        break;
      std::this_thread::sleep_for(std::chrono::milliseconds(1500 * (attempt + 1)));
    }
    if (allowMissing && response.status == 404)
      return {};
    if (response.status == 503 || response.status == 429)
      throw std::runtime_error("The artwork service is busy right now. Try again in a few minutes.");
    if (response.status != 200)
      throw std::runtime_error(
          fmt::format("The artwork service returned HTTP {}.", response.status));
    return std::move(response.body);
  }

private:
  tls::CertificateAuthorities authorities;
};
} // namespace XboxArtwork
