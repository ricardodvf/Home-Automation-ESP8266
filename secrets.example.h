// Template for secrets.h. Copy it to secrets.h (git-ignored) and fill in your networks.
// The base station tries every listed network and joins the strongest one in range.
#pragma once

struct WifiNetwork { const char *ssid; const char *password; };

const WifiNetwork WIFI_NETWORKS[] = {
  { "your-network", "your-password" },
  // { "second-network", "second-password" },
};

// Login for the web interface (http://homeautomation.local/). Use a password you don't use anywhere else:
// the page is plain HTTP, meant for the home network only.
#define WEB_USERNAME "admin"
#define WEB_PASSWORD "change-me"
