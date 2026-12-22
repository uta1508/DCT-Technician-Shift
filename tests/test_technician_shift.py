import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, ".locals")
from lupa.lua54 import LuaRuntime


ROOT = Path(__file__).resolve().parents[1]
MOD = ROOT / "DCTTechnicianShift/mod"
if not MOD.is_dir():
    MOD = ROOT / "mod"


class TechnicianShiftTest(unittest.TestCase):
    def runtime(self, value=None, dll_available=True):
        lua = LuaRuntime()
        lua.globals().config_value = value
        lua.globals().dll_available = dll_available
        lua.execute("""
            entries = {{target='settings:DCTBladeSettings', set={MaxKeepSpares=100}}}
            handlers, native_handlers, logs, warnings = {}, {}, {}, {}
            settings = {MaxKeepSpares=8}
            authority = true
            DCT = {
                config = function(defaults)
                    if config_value ~= nil then defaults.max_blade_spares = config_value end
                    return defaults
                end,
                untweak = function() entries = {} end,
                tweak = function(e) table.insert(entries, e) end,
                on = function(event, callback) handlers[event] = callback end,
                has_authority = function() return authority end,
                object = function(path)
                    assert(path == '/Script/AITycoon.Default__DCTBladeSettings')
                    return settings
                end,
                log = function(fmt, ...) table.insert(logs, string.format(fmt, ...)) end,
                warn = function(fmt, ...) table.insert(warnings, string.format(fmt, ...)) end,
                dll = function(name)
                    assert(name == 'TechnicianShift.dll')
                    if not dll_available then return nil, 'unavailable' end
                    return {call=function(action) assert(action=='start') return 'active' end}
                end,
                on_native = function(event, callback) native_handlers[event] = callback end
            }
            function verify(expected)
                assert(#entries == 1, 'duplicate or missing tweak')
                assert(entries[1].target == 'settings:DCTBladeSettings')
                assert(entries[1].set.MaxKeepSpares == expected, 'incorrect maximum')
                settings.MaxKeepSpares = entries[1].set.MaxKeepSpares
                handlers.tweaks_applied()
                assert(logs[#logs] == 'Blade spare limit active (' .. expected .. ')')
            end
        """)
        lua.execute((MOD / "main.lua").read_text(encoding="utf-8"))
        return lua

    def test_launcher_manifest(self):
        manifest = json.loads((MOD / "mod.json").read_text(encoding="utf-8"))
        setting = manifest["settings"][0]
        self.assertEqual(manifest["id"], "DCTTechnicianShift")
        self.assertEqual(manifest["name"], "Technician Shift")
        self.assertEqual(manifest["coop"], "working")
        self.assertNotIn("descriptions", manifest)
        self.assertIsInstance(setting["label"], str)
        self.assertIsInstance(setting["help"], str)
        self.assertTrue(setting["label"].isascii() and setting["help"].isascii())
        self.assertEqual(setting["key"], "max_blade_spares")
        self.assertEqual(setting["type"], "number")
        self.assertEqual((setting["min"], setting["max"], setting["step"]), (8, 100, 1))
        self.runtime().globals().verify(setting["default"])
        self.assertEqual(json.loads((MOD / "tweaks/spares.json").read_text())["tweaks"], [])

    def test_limits_and_invalid_configuration(self):
        for value, expected in [(None, 100), (8, 8), (37, 37), (100, 100), (-20, 8), (501, 100),
                                (22.7, 22), ("bad", 100), (True, 100), (float("nan"), 100),
                                (float("inf"), 100), (float("-inf"), 100)]:
            with self.subTest(value=value):
                self.runtime(value).globals().verify(expected)

    def test_reload_and_native_hook(self):
        lua = self.runtime(48)
        lua.execute("""
            assert(logs[#logs] == 'Technician hook active')
            verify(48)
            entries = {}
            config_value = 17
            handlers.data_reloaded()
            handlers.data_reloaded()
            verify(17)
            native_handlers['DCTTechnicianShift.paused_work']()
            assert(logs[#logs] == 'Technician work ran during Time Stop')
            authority = false
            local count = #logs
            handlers.tweaks_applied()
            assert(#logs == count)
        """)

    def test_spares_still_work_if_dll_missing(self):
        lua = self.runtime(40, dll_available=False)
        lua.globals().verify(40)
        self.assertIn("Technician hook inactive", lua.globals().warnings[1])


if __name__ == "__main__":
    unittest.main()
