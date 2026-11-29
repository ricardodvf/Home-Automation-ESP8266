// Template for secrets.h. Copy it to secrets.h (git-ignored) and fill in your networks.
// The base station tries every listed network and joins the strongest one in range.
#pragma once

struct WifiNetwork { const char *ssid; const char *password; };

const WifiNetwork WIFI_NETWORKS[] = {
  { "your-network", "your-password" },
  // { "second-network", "second-password" },
};
