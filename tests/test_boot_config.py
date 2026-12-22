"""NEXUSWAVE-FIRMWARE - the boot configuration file matches the defaults of the model.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import json
import re
import unittest
from pathlib import Path

BASE = Path(__file__).resolve().parents[1] / "firmware_base"

DEFAULTS = {
    "step_timeout_ms": "kDefaultStepTimeoutMs",
    "watchdog_timeout_ms": "kDefaultWatchdogTimeoutMs",
    "max_boot_attempts": "kDefaultMaxBootAttempts",
}


class BootConfigTest(unittest.TestCase):
    def test_file_matches_header_defaults(self):
        config = json.loads((BASE / "boot.config.json").read_text(encoding="utf-8"))
        self.assertEqual(set(config), set(DEFAULTS))
        header = (BASE / "core" / "boot_sequence.hpp").read_text(encoding="utf-8")
        for key, constant in DEFAULTS.items():
            match = re.search(constant + r"\s*=\s*(\d+)", header)
            self.assertIsNotNone(match, constant)
            self.assertEqual(config[key], int(match.group(1)), key)
            self.assertGreater(config[key], 0, key)

    def test_manifest_lists_the_files(self):
        manifest = json.loads((BASE / "manifest.json").read_text(encoding="utf-8"))
        for name in ("core/boot_sequence.hpp", "boot.config.json"):
            self.assertIn(name, manifest["files"])
            self.assertTrue((BASE / name).is_file(), name)


if __name__ == "__main__":
    unittest.main()
