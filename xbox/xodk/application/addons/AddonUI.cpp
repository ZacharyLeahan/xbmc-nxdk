// SPDX-License-Identifier: GPL-2.0-or-later
#include "AddonUI.h"

#include "ServiceBroker.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "utils/Variant.h"

#include <future>
#include <stdexcept>

#include <xodk/network/tls.hpp>

namespace KODI::Xbox::AddonUI
{
int Choose(const std::string& heading, const std::vector<std::string>& rows, int selected)
{
  auto* menu = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!menu || rows.empty())
    return -1;
  menu->Reset();
  menu->SetHeading(heading);
  for (const auto& row : rows)
    menu->Add(row);
  if (selected >= 0 && static_cast<size_t>(selected) < rows.size())
    menu->SetSelected(selected);
  menu->Open();
  return menu->IsConfirmed() ? menu->GetSelectedItem() : -1;
}

void Notice(const std::string& title, const std::string& message)
{
  CGUIDialogOK::ShowAndGetInput(title, message);
}

bool Run(const std::string& title, const std::string& text,
         const std::function<void(const std::atomic<bool>&, std::atomic<int>&)>& work)
{
  using namespace std::chrono_literals;
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
      WINDOW_DIALOG_PROGRESS);
  if (!dialog)
    return false;
  std::atomic<bool> cancel{false};
  std::atomic<int> percent{0};
  dialog->SetHeading(title);
  dialog->SetText(text);
  dialog->SetCanCancel(true);
  dialog->SetPercentage(0);
  dialog->Open();
  try
  {
    auto worker = std::async(std::launch::async, [&] { work(cancel, percent); });
    while (worker.wait_for(16ms) != std::future_status::ready)
    {
      if (!cancel && dialog->IsCanceled())
      {
        cancel = true;
        dialog->SetText("Canceling…");
      }
      dialog->SetPercentage(percent.load());
      dialog->Progress();
    }
    cancel = cancel || dialog->IsCanceled();
    worker.get();
  }
  catch (const std::exception& e)
  {
    dialog->Close();
    if (!cancel)
      Notice(title, e.what());
    return false;
  }
  dialog->Close();
  return !cancel;
}

std::string Get(const std::string& url, size_t maxBytes)
{
  namespace tls = xodk::network::tls;
  tls::CertificateAuthorities ca;
  auto rc = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
  if (rc == tls::Result::FILE_UNREADABLE)
    rc = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  tls::ClientSettings settings;
  settings.authorities = &ca;
  settings.timeout = std::chrono::seconds(8);
  const tls::HttpHeader headers[] = {{"User-Agent", "Kodi-Xbox-Omega/1.0"}};
  tls::HttpRequestOptions request;
  request.headers = headers;
  request.mostRedirects = 0;
  tls::HttpResponse response;
  rc = tls::HttpsGet(url.c_str(), settings, request, &response, maxBytes);
  if (rc != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(rc));
  if (response.status != 200)
    throw std::runtime_error("The service returned HTTP " + std::to_string(response.status) + ".");
  return std::move(response.body);
}

std::string ReadProfile(const std::string& file, size_t maxBytes)
{
  XFILE::CFile input;
  auto path = CSpecialProtocol::TranslatePath("special://profile/" + file);
  if (!XFILE::CFile::Exists(path))
    return {};
  if (!input.Open(path) || input.GetLength() < 0 ||
      static_cast<uint64_t>(input.GetLength()) > maxBytes)
    throw std::runtime_error("Could not open " + file + " within the file size limit.");
  std::string data(static_cast<size_t>(input.GetLength()), '\0');
  if (input.Read(data.data(), data.size()) != static_cast<ssize_t>(data.size()))
    throw std::runtime_error("Cannot read " + file + ".");
  return data;
}
} // namespace KODI::Xbox::AddonUI
