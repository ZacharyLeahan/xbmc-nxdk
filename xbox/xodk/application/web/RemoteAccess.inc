// SPDX-License-Identifier: GPL-2.0-or-later
struct PairSession { std::string id; uint64_t started{}; bool dispatched{}; };
std::map<std::string,PairSession> pairSessions;

Json RemoteProvider(const std::string& provider)
{
  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  const bool enabled = settings->GetBool("services."+provider);
  bool ready = false;
  std::string status, endpoint, browser;
  if (provider == "tailscale")
  {
    auto mesh = kodi::tailscale::MeshStatus();
    ready = mesh.url.rfind("http://",0) == 0 && mesh.url == mesh.status;
    status = ready ? "connected" : !mesh.url.empty() ? "approval_required" : mesh.status;
    if (ready)
    {
      browser = mesh.url;
      endpoint = mesh.url + "mcp";
    }
  }
  else
  {
#ifdef KODI_XBOX_NGROK
    status = TunnelStatus();
    ready = enabled && status == "Accepting HTTPS requests";
    if (ready) endpoint = "https://"+settings->GetString("services.ngrokdomain")+"/mcp";
#else
    status = "unavailable in this build";
#endif
  }
  return {{"enabled",enabled},{"ready_on_console",enabled && ready},{"status",status},
          {"endpoint",endpoint.empty() ? Json(nullptr) : Json(endpoint)},
          {"mcp_url",enabled && ready ? Json(endpoint) : Json(nullptr)},
          {"browser_url",enabled && !browser.empty() ? Json(browser) : Json(nullptr)}};
}

Json RemoteAccess(const Json& args, const std::string& ingress)
{
  static const auto instance = StringUtils::CreateUUID();
  const auto action = args.at("action").get<std::string>();
  if (action == "get_state")
    return {{"instance_id",instance},{"ingress",ingress},{"ngrok",RemoteProvider("ngrok")},
            {"tailscale",RemoteProvider("tailscale")}};
  if (action != "begin_setup" && action != "setup_status") throw -32602;
  auto provider = args.value("provider",std::string{});
  if (action == "setup_status")
    for (const auto& [name,session] : pairSessions)
      if (session.id == args.at("setup_id")) provider = name;
  if (provider != "ngrok" && provider != "tailscale") throw -32602;
  auto info = RemoteProvider(provider);
  auto& session = pairSessions[provider];
  if (action == "setup_status" && session.id != args.at("setup_id")) throw -32602;
  const auto now = KeQueryInterruptTime();
  const bool expired = session.id.empty() || now-session.started >= 600*ticksPerSecond;
  if (action == "begin_setup" && expired)
  {
    if (!info["ready_on_console"].get<bool>() && CServiceBroker::GetGUI()->GetWindowManager().HasModalDialog(false))
      throw std::runtime_error("Close the current TV dialog before pairing");
    session = {StringUtils::CreateUUID(),now,false};
    if (!info["ready_on_console"].get<bool>())
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_EXECUTE_BUILT_IN,-1,-1,nullptr,"Xbox.RunSetupJob("+session.id+")");
  }
  info["setup_id"] = session.id;
  info["instance_id"] = instance;
  info["stage"] = info["ready_on_console"].get<bool>() ? "verify_from_client" :
                  (action=="setup_status" && expired ? "expired" : "follow_tv_pairing");
  info["next_step"] = provider=="ngrok" ? "Connections > Public access > Show setup code for ngrok. Approve on home Wi-Fi" :
                                          "Connections > Tailscale > Set up Tailscale. Approve on your phone";
  return info;
}
