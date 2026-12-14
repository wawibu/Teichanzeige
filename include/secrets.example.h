#pragma once

namespace secrets {

constexpr char wifiSsid[] = "YOUR_WIFI_SSID";
constexpr char wifiPassword[] = "YOUR_WIFI_PASSWORD";

constexpr bool useStaticIp = false;
constexpr char staticIp[] = "192.168.1.42";
constexpr char gateway[] = "192.168.1.1";
constexpr char subnet[] = "255.255.255.0";
constexpr char dns1[] = "192.168.1.1";
constexpr char dns2[] = "1.1.1.1";

constexpr char mqttBroker[] = "192.168.1.10";
constexpr unsigned int mqttPort = 1883;
constexpr char mqttUsername[] = "";
constexpr char mqttPassword[] = "";
constexpr char otaPassword[] = "";
constexpr char recoveryApPassword[] = "";

}  // namespace secrets
