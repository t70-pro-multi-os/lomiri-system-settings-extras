# SPDX-License-Identifier: GPL-3.0-only
"""The proxy of the network in use, as System Settings saves it per network.

Android has a proxy for each network: none, manual (host, port, bypass list)
or a PAC URL. System Settings' network page keeps it in the NetworkManager
profile:

  - PAC URL: NetworkManager's own proxy setting (method auto, pac-url);
  - manual: NetworkManager has no manual proxy, so the profile's "user"
    setting (NetworkManager's data for applications) holds
    org.t70pro.proxy.mode=manual, .host, .port and .exclude (a comma list).

The network in use is NetworkManager's primary connection; when that is a
VPN without a proxy of its own, the proxy of the network under it, as
Android does.

Proxies with a user name and password are not taken (System Settings refuses
them): nothing here can hold a password safely for every app.
"""

import gi

gi.require_version("NM", "1.0")
from gi.repository import NM  # noqa: E402

MODE_KEY = "org.t70pro.proxy.mode"
HOST_KEY = "org.t70pro.proxy.host"
PORT_KEY = "org.t70pro.proxy.port"
EXCLUDE_KEY = "org.t70pro.proxy.exclude"

VPN_TYPES = {"vpn", "wireguard", "tun"}
NONE = {"mode": "none"}
# Always direct, as Android's and GNOME's defaults.
LOCAL = ["localhost", "127.0.0.0/8", "::1"]


def of_connection(connection):
    """{mode: none} / {mode: manual, host, port, exclude} / {mode: auto, pac}."""
    proxy = connection.get_setting_proxy()
    if proxy is not None and proxy.get_method() == NM.SettingProxyMethod.AUTO:
        return {"mode": "auto", "pac": proxy.get_pac_url() or ""}
    user = connection.get_setting_by_name(NM.SETTING_USER_SETTING_NAME)
    if user is not None and user.get_data(MODE_KEY) == "manual":
        host = (user.get_data(HOST_KEY) or "").strip()
        try:
            port = int(user.get_data(PORT_KEY) or "0")
        except ValueError:
            port = 0
        exclude = [e.strip() for e in (user.get_data(EXCLUDE_KEY) or "").split(",") if e.strip()]
        if host and "@" not in host and "/" not in host and 0 < port < 65536:
            return {"mode": "manual", "host": host, "port": port, "exclude": exclude}
    return dict(NONE)


def effective(client):
    """The proxy of the network in use and that network's name (or None)."""
    primary = client.get_primary_connection() if client.get_nm_running() else None
    if primary is None:
        return dict(NONE), None
    candidates = [primary]
    if primary.get_connection_type() in VPN_TYPES:
        under = [ac for ac in client.get_active_connections()
                 if ac is not primary and ac.get_connection_type() not in VPN_TYPES
                 and ac.get_state() == NM.ActiveConnectionState.ACTIVATED]
        under.sort(key=lambda ac: not (ac.get_default() or ac.get_default6()))
        candidates += under
    for active in candidates:
        connection = active.get_connection()
        if connection is None:
            continue
        proxy = of_connection(connection)
        if proxy["mode"] != "none":
            return proxy, active.get_id()
    return dict(NONE), primary.get_id()


def proxy_url(proxy):
    host = proxy["host"]
    if ":" in host:  # an IPv6 address
        host = "[%s]" % host
    return "http://%s:%d/" % (host, proxy["port"])


def no_proxy(proxy):
    """The bypass list as curl, wget, Python, Qt and Chromium read no_proxy:
    a leading dot, not a star, for a domain and its subdomains."""
    entries = ["localhost", "127.0.0.1", "::1"]
    for e in proxy.get("exclude", []):
        e = e[1:] if e.startswith("*.") else e
        if e not in entries:
            entries.append(e)
    return ",".join(entries)


# Environment variables this sets or clears, each also in upper case except
# auto_proxy, which only Chromium reads (lower case).
ENV_NAMES = ["http_proxy", "https_proxy", "ftp_proxy", "all_proxy", "no_proxy"]
ALL_ENV = ENV_NAMES + [n.upper() for n in ENV_NAMES] + ["auto_proxy"]


def environment(proxy):
    """(variables to set, names to clear)."""
    values = {}
    if proxy["mode"] == "manual":
        url = proxy_url(proxy)
        for name in ("http_proxy", "https_proxy", "ftp_proxy"):
            values[name] = values[name.upper()] = url
        values["no_proxy"] = values["NO_PROXY"] = no_proxy(proxy)
    elif proxy["mode"] == "auto" and proxy.get("pac"):
        # A PAC file has no environment form; Chromium and Electron alone
        # read auto_proxy.
        values["auto_proxy"] = proxy["pac"]
    return values, [n for n in ALL_ENV if n not in values]
