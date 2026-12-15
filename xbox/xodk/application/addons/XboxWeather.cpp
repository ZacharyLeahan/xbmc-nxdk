// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxWeather.h"

#include "AddonUI.h"
#include "AtomicFile.h"
#include "LangInfo.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "XBDateTime.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "utils/Speed.h"
#include "utils/Temperature.h"
#include "utils/Variant.h"
#include "weather/WeatherManager.h"

#include <cmath>
#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace KODI::Xbox::Weather
{
namespace
{
using Json = nlohmann::json;
constexpr char file[] = "xbox-weather.json";
constexpr char title[] = "Weather · Open-Meteo";
constexpr char credit[] = "Open-Meteo / GeoNames · CC BY 4.0";
struct City
{
  std::string name;
  double latitude;
  double longitude;
};

struct Condition
{
  const char* text;
  int icon;
};

// WMO interpretation codes from https://open-meteo.com/en/docs
Condition Conditions(int code, bool day = true)
{
  switch (code)
  {
    case 0: return {"Clear", day ? 32 : 31};
    case 1: return {"Mainly clear", day ? 34 : 33};
    case 2: return {"Partly cloudy", day ? 30 : 29};
    case 3: return {"Overcast", 26};
    case 45: case 48: return {"Fog", 20};
    case 51: case 53: case 55: return {"Drizzle", 9};
    case 56: case 57: return {"Freezing drizzle", 8};
    case 61: case 63: case 65: return {"Rain", 12};
    case 66: case 67: return {"Freezing rain", 10};
    case 71: case 73: case 75: case 77: return {"Snow", 16};
    case 80: case 81: case 82: return {"Rain showers", 11};
    case 85: case 86: return {"Snow showers", 14};
    case 95: case 96: case 99: return {"Thunderstorms", 4};
    default: throw std::runtime_error("Unknown forecast code.");
  }
}

double Number(const Json& v, double low, double high)
{
  double n = v.get<double>();
  if (!std::isfinite(n) || n < low || n > high)
    throw std::runtime_error("Invalid forecast value.");
  return n;
}

City Location(const Json& city)
{
  std::string name = city.at("name").get<std::string>();
  if (name.empty() || name.size() > 180 || name.find_first_of("[]\r\n") != std::string::npos)
    throw std::runtime_error("Invalid city name.");
  return {name, Number(city.at("latitude"), -90, 90), Number(city.at("longitude"), -180, 180)};
}

std::string Date(const Json& json, bool withTime)
{
  const auto str = json.get<std::string>();
  const std::string pattern = withTime ? "0000-00-00T00:00" : "0000-00-00";
  if (str.size() == pattern.size())
  {
    size_t i = 0;
    for (; i < pattern.size(); ++i)
      if (pattern[i] == '0' ? (str[i] < '0' || str[i] > '9') : str[i] != pattern[i])
        break;
    if (i == pattern.size())
    {
      const auto month = std::stoi(str.substr(5, 2));
      const auto day = std::stoi(str.substr(8, 2));
      if (month >= 1 && month <= 12 && day >= 1 && day <= 31)
        return str;
    }
  }
  throw std::runtime_error("Invalid forecast date.");
}

struct Forecast
{
  City city;
  Json data;
  std::string stamp;
};

Forecast Parse(const Json& root)
{
  const auto& data = root.at("forecast");
  const auto& now = data.at("current");
  auto stamp = Date(now.at("time"), true);
  stamp[10] = ' ';
  Number(now.at("temperature_2m"), -110, 80);
  Number(now.at("apparent_temperature"), -160, 140);
  Number(now.at("dew_point_2m"), -160, 80);
  Number(now.at("relative_humidity_2m"), 0, 100);
  Number(now.at("wind_speed_10m"), 0, 600);
  Number(now.at("wind_direction_10m"), 0, 360);
  Number(now.at("precipitation"), 0, 2000);
  Number(now.at("is_day"), 0, 1);
  Conditions(now.at("weather_code").get<int>());
  const auto& daily = data.at("daily");
  for (int i = 0; i < NUM_DAYS; ++i)
  {
    Date(daily.at("time").at(i), false);
    Conditions(daily.at("weather_code").at(i).get<int>());
    Number(daily.at("temperature_2m_min").at(i), -110, 80);
    Number(daily.at("temperature_2m_max").at(i), -110, 80);
  }
  for (const auto* field : {"sunrise", "sunset"})
    if (!daily.at(field).at(0).is_null())
      Date(daily.at(field).at(0), true);
  return {Location(root), data, stamp};
}

Forecast Saved()
{
  try
  {
    return Parse(Json::parse(AddonUI::ReadProfile(file), nullptr, false));
  }
  catch (const std::exception&)
  {
    return {};
  }
}

std::string Temperature(const Json& j)
{
  return fmt::format("{:.0f}", CTemperature::CreateFromCelsius(j.get<double>())
                                    .To(g_langInfo.GetTemperatureUnit()));
}

bool Search(City& city)
{
  std::string query;
  if (!CGUIKeyboardFactory::ShowAndGetInput(query, CVariant{"City name"}, false) ||
      query.size() > 100 ||
      !CGUIDialogYesNo::ShowAndGetInput(title, "Search Open-Meteo for “" + query +
          "”? Choosing a result sends its coordinates for a seven-day forecast."))
    return false;
  std::vector<City> places;
  std::vector<std::string> labels;
  if (!AddonUI::Run(title, "Looking up cities…", [&](const auto&, auto& progress) {
    const auto response = AddonUI::Get("https://geocoding-api.open-meteo.com/v1/search?name=" +
        CURL::Encode(query) + "&count=8&language=en&format=json");
    const auto json = Json::parse(response, nullptr, false);
    if (!json.is_object())
      throw std::runtime_error("The city search returned invalid data.");
    if (!json.contains("results"))
      throw std::runtime_error("No cities found. Try a longer name.");
    for (const auto& result : json.at("results"))
    {
      City place = Location(result);
      for (const auto* field : {"admin1", "country"})
        if (result.contains(field) && result.at(field) != place.name)
          place.name += ", " + result.at(field).get<std::string>();
      labels.push_back(place.name);
      places.push_back(place);
    }
    progress = 100;
  }))
    return false;
  const int pick = AddonUI::Choose("Choose a city · GeoNames", labels);
  if (pick < 0)
    return false;
  city = places[pick];
  return true;
}

bool Fetch(const City& city)
{
  std::string cache;
  if (!AddonUI::Run(title, "Getting the forecast for " + city.name, [&](const auto&, auto& progress) {
    const auto response = AddonUI::Get(
        fmt::format("https://api.open-meteo.com/v1/forecast?latitude={:.4f}&longitude={:.4f}",
                    city.latitude, city.longitude) +
        "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,"
        "wind_speed_10m,wind_direction_10m,precipitation,dew_point_2m,is_day"
        "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset"
        "&timezone=auto&forecast_days=7", 32768);
    try
    {
      Json root{{"name", city.name}, {"latitude", city.latitude}, {"longitude", city.longitude},
                {"forecast", Json::parse(response)}};
      Parse(root);
      cache = root.dump();
    }
    catch (const std::exception&)
    {
      throw std::runtime_error("Incomplete forecast. Your saved weather has been kept.");
    }
    progress = 100;
  }))
    return false;
  if (AtomicFile::WriteAtomic(CSpecialProtocol::TranslatePath("special://profile/" +
                                                              std::string(file)), cache))
    return true;
  AddonUI::Notice(title, "Could not save the forecast. Check free space.");
  return false;
}
} // namespace

bool Load(CGUIWindow& window, CWeatherInfo& info)
{
  auto saved = Saved();
  window.SetProperty("WeatherProvider", saved.stamp.empty() ? "Select to set up weather" :
                     "Open-Meteo · Saved " + saved.stamp + " (city time)");
  window.SetProperty("Daily.IsFetched", "");
  window.SetProperty("Location1", saved.city.name);
  window.SetProperty("Locations", saved.stamp.empty() ? "0" : "1");
  window.SetProperty("Today.Sunrise", "");
  window.SetProperty("Today.Sunset", "");
  window.SetProperty("Current.Precipitation", "");
  if (saved.stamp.empty())
  {
    for (int i = 1; i <= NUM_DAYS; ++i)
      for (auto property : {"ShortDay", "LongDay", "ShortDate", "LowTemperature", "HighTemperature",
                            "Outlook", "FanartCode", "OutlookIcon"})
        window.SetProperty(fmt::format("Daily.{}.{}", i, property), "");
    return false;
  }
  const auto& now = saved.data.at("current");
  const auto& daily = saved.data.at("daily");
  const auto condition = Conditions(now.at("weather_code").get<int>(), now.at("is_day") == 1);
  info.location = saved.city.name;
  info.lastUpdateTime = saved.stamp;
  info.currentConditions = condition.text;
  info.currentIcon = fmt::format("{}/{}.png", ICON_ADDON_PATH, condition.icon);
  info.currentTemperature = Temperature(now.at("temperature_2m"));
  info.currentFeelsLike = Temperature(now.at("apparent_temperature"));
  info.currentHumidity = fmt::format("{}%", now.at("relative_humidity_2m").get<int>());
  info.currentDewPoint = Temperature(now.at("dew_point_2m"));
  constexpr const char* directions[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  auto wind = CSpeed::CreateFromKilometresPerHour(now.at("wind_speed_10m").get<double>());
  const int direction = static_cast<int>((now.at("wind_direction_10m").get<double>() + 22.5) / 45);
  info.currentWind = fmt::format("{} {:.0f} {}", directions[direction % 8],
                                 wind.To(g_langInfo.GetSpeedUnit()), g_langInfo.GetSpeedUnitString());
  window.SetProperty("Current.Precipitation",
                     fmt::format("{:.1f} mm", now.at("precipitation").get<double>()));
  for (auto field : {"sunrise", "sunset"})
    if (!daily.at(field).at(0).is_null())
      window.SetProperty(std::string("Today.") + field, Date(daily.at(field).at(0), true).substr(11));
  for (int i = 0; i < NUM_DAYS; ++i)
  {
    const auto date = Date(daily.at("time").at(i), false);
    CDateTime day;
    day.SetFromDBDate(date);
    const auto forecast = Conditions(daily.at("weather_code").at(i).get<int>());
    auto& f = info.forecast[i];
    f.m_icon = fmt::format("{}/{}.png", ICON_ADDON_PATH, forecast.icon);
    f.m_day = g_localizeStrings.Get(11 + (day.GetDayOfWeek() + 6) % 7);
    f.m_high = Temperature(daily.at("temperature_2m_max").at(i));
    f.m_low = Temperature(daily.at("temperature_2m_min").at(i));
    f.m_overview = forecast.text;
    // Estuary uses one-based Daily.N and zero-based DayN properties.
    const auto prefix = fmt::format("Daily.{}.", i + 1);
    window.SetProperty(prefix + "ShortDay", g_localizeStrings.Get(41 + (day.GetDayOfWeek() + 6) % 7));
    window.SetProperty(prefix + "LongDay", f.m_day);
    window.SetProperty(prefix + "ShortDate", day.GetAsLocalizedDate(false));
    window.SetProperty(prefix + "LowTemperature", f.m_low + g_langInfo.GetTemperatureUnitString());
    window.SetProperty(prefix + "HighTemperature", f.m_high + g_langInfo.GetTemperatureUnitString());
    window.SetProperty(prefix + "Outlook", f.m_overview);
    window.SetProperty(prefix + "FanartCode", std::to_string(forecast.icon));
    window.SetProperty(prefix + "OutlookIcon", std::to_string(forecast.icon) + ".png");
  }
  window.SetProperty("Daily.IsFetched", "true");
  return true;
}

void Browse()
{
  auto saved = Saved();
  auto& wm = CServiceBroker::GetGUI()->GetWindowManager();
  const bool setup = saved.stamp.empty();
  std::vector<std::string> rows;
  if (!setup)
    rows = {"View saved forecast · " + saved.stamp + " local time", "Refresh from Open-Meteo"};
  rows.emplace_back("Choose a city");
  if (!setup)
    rows.emplace_back("Forget this city and its forecast");
  rows.emplace_back(credit);
  int choice = AddonUI::Choose(setup ? title : saved.city.name, rows);
  if (choice < 0)
    return;
  if (choice == static_cast<int>(rows.size()) - 1)
  {
    AddonUI::Notice(title, "Forecast from open-meteo.com. Cities from geonames.org. CC BY 4.0. "
                           "Kodi converts units and weather codes. Free API for non-commercial use.");
    return;
  }
  if (setup)
    choice = 2;
  if (choice == 3)
  {
    if (!CGUIDialogYesNo::ShowAndGetInput(title, "Remove the city and forecast from this profile?"))
      return;
    if (!XFILE::CFile::Delete(CSpecialProtocol::TranslatePath("special://profile/" + std::string(file))))
    {
      AddonUI::Notice(title, "Could not clear the saved forecast.");
      return;
    }
    CServiceBroker::GetWeatherManager().Reset();
  }
  else if (choice != 0)
  {
    if (choice == 2 && !Search(saved.city))
      return;
    if (!Fetch(saved.city))
      return;
  }
  CServiceBroker::GetWeatherManager().Refresh();
  if (choice != 3 && !wm.IsWindowActive(WINDOW_WEATHER))
    wm.ActivateWindow(WINDOW_WEATHER);
}
} // namespace KODI::Xbox::Weather
