"""NEXUSWAVE-FIRMWARE - the pin map file agrees with the board header, and the web panel speaks eight languages.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

PLATFORM = Path(__file__).resolve().parents[1] / "firmware_base" / "esp" / "nexuswave_platform"
HEADER_NAMES = {
    "kEthMdc": "mdc", "kEthMdio": "mdio", "kEthPhyReset": "phy_reset", "kEthRefClock": "ref_clock",
    "kEthTxEnable": "tx_enable", "kEthTxd0": "txd0", "kEthTxd1": "txd1", "kEthCrsDv": "crs_dv", "kEthRxd0": "rxd0",
    "kEthRxd1": "rxd1", "kI2cSda": "i2c_sda", "kI2cScl": "i2c_scl", "kI2sDataOut": "i2s_data_out",
    "kI2sWordSelect": "i2s_word_select", "kI2sDataIn": "i2s_data_in", "kI2sBitClock": "i2s_bit_clock",
    "kI2sMasterClock": "i2s_master_clock", "kAmplifierEnable": "amplifier_enable",
}


def read(name: str) -> str:
    return (PLATFORM / name).read_text(encoding="utf-8")


class PinMap(unittest.TestCase):
    def setUp(self) -> None:
        self.map = json.loads(read("pins_p4_eth.json"))

    def test_nothing_is_claimed_as_confirmed(self) -> None:
        self.assertFalse(self.map["confirmed_on_board"])
        for pin in self.map["pins"]:
            self.assertFalse(pin["confirmed_on_board"], pin["signal"])
            self.assertIn(pin["source"], ("schematic", "documentation"), pin["signal"])

    def test_no_pin_is_given_twice(self) -> None:
        numbers = [pin["gpio"] for pin in self.map["pins"]]
        self.assertEqual(len(numbers), len(set(numbers)))

    def test_the_header_has_the_same_numbers(self) -> None:
        header = {name: int(number) for name, number in re.findall(r"constexpr int (k\w+) = (\d+);", read("board_p4_eth.hpp"))}
        header.pop("kEthPhyAddress")
        mapped = {pin["signal"]: pin["gpio"] for pin in self.map["pins"]}
        self.assertEqual(set(header), set(HEADER_NAMES))
        for constant, signal in HEADER_NAMES.items():
            self.assertEqual(header[constant], mapped[signal], constant)


class Panel(unittest.TestCase):
    def test_eight_languages_with_the_same_texts(self) -> None:
        script = read("panel.js")
        block = script.split("const TEXTS = {", 1)[1].split("\n};", 1)[0]
        texts = json.loads("{" + block + "}")
        self.assertEqual(sorted(texts), sorted(["en", "es", "de", "fr", "it", "ja", "zh", "pt"]))
        for language, table in texts.items():
            self.assertEqual(set(table), set(texts["en"]), language)
            self.assertTrue(all(table.values()), language)
        for key in re.findall(r'(?:t|say|section|button\(\w+,)\s*\(?\s*"(\w+)"', script):
            if key not in ("tr", "td"):
                self.assertIn(key, texts["en"])

    def test_every_setting_has_a_name_and_a_place(self) -> None:
        config = (PLATFORM.parents[1] / "core" / "node_config.hpp").read_text(encoding="utf-8")
        keys = re.findall(r'\{"([a-z0-9_]+)", [a-z0-9_]+\}', config.split("values() const {", 1)[1].split("};", 1)[0])
        self.assertGreater(len(keys), 25)
        script = read("panel.js")
        groups = script.split("const GROUPS = {", 1)[1].split("};", 1)[0]
        for key in keys:
            self.assertIn(f'"k_{key}"', script)
            self.assertIn(f'"{key}"', groups)

    def test_the_page_has_no_inline_script_or_style(self) -> None:
        page = read("panel.html")
        self.assertNotRegex(page, r"<script>|<style|\sstyle=|\son\w+=")

    def test_every_secret_field_has_an_eye(self) -> None:
        script = read("panel.js")
        # A password box is only ever made by field(), which gives it the button that shows and hides it.
        self.assertIn('if (type === "password") eye(label, input);', script)
        self.assertEqual(re.findall(r'\.type\s*=\s*"password"', script), [])
        self.assertNotRegex(read("panel.html"), r'type="password"')

    def test_the_files_are_embedded(self) -> None:
        build = read("CMakeLists.txt")
        for name in ("panel.html", "panel.js", "panel.css", "pins_p4_eth.json"):
            self.assertIn(f'"{name}"', build)


if __name__ == "__main__":
    unittest.main()
