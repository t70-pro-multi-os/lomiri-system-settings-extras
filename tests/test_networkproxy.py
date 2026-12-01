# SPDX-License-Identifier: GPL-3.0-only
"""networkproxy: reading a profile's proxy, also from the keys an earlier
version of System Settings wrote, on profiles made here (no NetworkManager
needed).

  python3 -m unittest discover -s tests   (from the source folder)
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "daemon"))
import networkproxy  # noqa: E402
from networkproxy import NM  # noqa: E402

EARLIER = "org.example.proxy"


def profile(user_data=None, pac=None):
    c = NM.SimpleConnection.new()
    s = NM.SettingConnection.new()
    s.set_property(NM.SETTING_CONNECTION_ID, "test")
    s.set_property(NM.SETTING_CONNECTION_UUID, NM.utils_uuid_generate())
    s.set_property(NM.SETTING_CONNECTION_TYPE, "802-3-ethernet")
    c.add_setting(s)
    c.add_setting(NM.SettingWired.new())
    if pac is not None:
        p = NM.SettingProxy.new()
        p.set_property(NM.SETTING_PROXY_METHOD, int(NM.SettingProxyMethod.AUTO))
        p.set_property(NM.SETTING_PROXY_PAC_URL, pac)
        c.add_setting(p)
    if user_data:
        u = NM.SettingUser.new()
        for k, v in user_data.items():
            u.set_data(k, v)
        c.add_setting(u)
    return c


def manual(ns, host="proxy.example.com", port="3128", exclude="example.org,*.local"):
    d = {ns + ".mode": "manual", ns + ".host": host, ns + ".port": port}
    if exclude is not None:
        d[ns + ".exclude"] = exclude
    return d


class Keys(unittest.TestCase):
    def test_current_keys_are_valid_user_data_keys(self):
        for key in (networkproxy.MODE_KEY, networkproxy.HOST_KEY, networkproxy.PORT_KEY,
                    networkproxy.EXCLUDE_KEY):
            self.assertTrue(NM.SettingUser.check_key(key), key)
        self.assertEqual(networkproxy.MODE_KEY, "com.lomiri.system-settings.proxy.mode")

    def test_read_current(self):
        c = profile(manual(networkproxy.NAMESPACE))
        self.assertEqual(networkproxy.of_connection(c),
                         {"mode": "manual", "host": "proxy.example.com", "port": 3128,
                          "exclude": ["example.org", "*.local"]})

    def test_read_earlier_namespace(self):
        c = profile(manual(EARLIER, exclude=None))
        self.assertEqual(networkproxy.of_connection(c),
                         {"mode": "manual", "host": "proxy.example.com", "port": 3128, "exclude": []})

    def test_current_wins(self):
        d = manual(EARLIER, host="old.example.com")
        d.update(manual(networkproxy.NAMESPACE, host="new.example.com"))
        self.assertEqual(networkproxy.of_connection(profile(d))["host"], "new.example.com")

    def test_pac_wins(self):
        c = profile(manual(EARLIER), pac="http://wpad.example.com/proxy.pac")
        self.assertEqual(networkproxy.of_connection(c),
                         {"mode": "auto", "pac": "http://wpad.example.com/proxy.pac"})

    def test_not_a_proxy_of_ours(self):
        # Someone else's keys that only look alike: no manual mode, or no
        # host and port.
        for d in ({"org.other.proxy.mode": "auto", "org.other.proxy.host": "h", "org.other.proxy.port": "1"},
                  {"org.other.proxy.mode": "manual", "org.other.proxy.host": "h"},
                  {"org.other.app.mode": "manual", "org.other.app.host": "h", "org.other.app.port": "1"}):
            self.assertEqual(networkproxy.of_connection(profile(d)), {"mode": "none"}, d)
            self.assertEqual(networkproxy.saved_values(profile(d)), {}, d)

    def test_none(self):
        self.assertEqual(networkproxy.of_connection(profile()), {"mode": "none"})
        self.assertEqual(networkproxy.saved_values(profile()), {})

    def test_earlier_namespaces(self):
        d = manual(EARLIER)
        d.update(manual(networkproxy.NAMESPACE))
        d.update({"org.other.app.key": "x"})
        user = profile(d).get_setting_by_name(NM.SETTING_USER_SETTING_NAME)
        self.assertEqual(networkproxy.earlier_namespaces(user), [EARLIER])


if __name__ == "__main__":
    unittest.main()
