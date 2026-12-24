"""NEXUSWAVE-FIRMWARE - the MQTT link of a node against a real broker with TLS, accounts and an access list.

Builds tests/twin/node_twin.cpp (the common base on a PC, simulated: no hardware and no RF) and needs g++, libmosquitto,
mosquitto, its clients and openssl. Without them the tests are skipped, unless NEXUSWAVE_REQUIRE_BROKER=1. Passwords,
authority and certificate are made for the run and thrown away.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
from __future__ import annotations

import json
import os
import queue
import secrets
import shutil
import socket
import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SERVER, NODE, OTHER = "nexuswave-server", "rds-1", "monitor-1"
# The example of docs/DEPLOY.md of NEXUSWAVE-SERVER: each node signs in with its node id and has only its own topics.
ACCESS = f"""user {SERVER}
topic read nexuswave/#
topic write nexuswave/+/node/command/#

pattern readwrite nexuswave/%u/#
"""
MISSING = [name for name in ("g++", "mosquitto", "mosquitto_passwd", "mosquitto_pub", "mosquitto_sub", "openssl")
           if not shutil.which(name)]
if not Path("/usr/include/mosquitto.h").is_file():
    MISSING.append("libmosquitto-dev")
REQUIRED = os.environ.get("NEXUSWAVE_REQUIRE_BROKER") == "1"


def free_port() -> int:
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Lines:
    """A process whose output lines wait in a queue."""

    def __init__(self, command: list[str], env: dict[str, str] | None = None) -> None:
        self.process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, env=env)
        self.lines: queue.Queue[str] = queue.Queue()
        self.reader = threading.Thread(target=lambda: [self.lines.put(line.rstrip("\n")) for line in self.process.stdout], daemon=True)
        self.reader.start()

    def wait_for(self, wanted, seconds: float = 10.0) -> str:
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            try:
                line = self.lines.get(timeout=0.1)
            except queue.Empty:
                continue
            if wanted(line):
                return line
        raise AssertionError("the expected line did not arrive")

    def drain(self, seconds: float) -> list[str]:
        time.sleep(seconds)
        out = []
        while not self.lines.empty():
            out.append(self.lines.get())
        return out

    def close(self) -> None:
        self.process.terminate()
        self.process.wait(10)
        self.reader.join(5)
        self.process.stdout.close()


@unittest.skipIf(MISSING and not REQUIRED, "skipped, missing: " + ", ".join(MISSING))
class NodeLinkBrokerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        assert not MISSING, "the broker tests are required here; missing: " + ", ".join(MISSING)
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.folder = Path(folder.name)
        cls.twin = cls.folder / "node_twin"
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", f"-I{ROOT / 'firmware_base' / 'core'}",
                        str(ROOT / "tests" / "twin" / "node_twin.cpp"), "-o", str(cls.twin), "-lmosquitto"], check=True)
        cls.passwords = {name: secrets.token_urlsafe(16) for name in (SERVER, NODE, OTHER)}
        accounts = cls.folder / "passwords"
        accounts.touch(mode=0o600)
        for name, password in cls.passwords.items():
            subprocess.run(["mosquitto_passwd", "-b", str(accounts), name, password], check=True, capture_output=True)
        (cls.folder / "access").write_text(ACCESS, encoding="utf-8")
        cls.authority = cls.certificate("broker")
        cls.stranger = cls.certificate("stranger")
        cls.port = free_port()
        config = cls.folder / "mosquitto.conf"
        config.write_text(f"listener {cls.port} 127.0.0.1\nallow_anonymous false\npassword_file {accounts}\n"
                          f"acl_file {cls.folder / 'access'}\ncertfile {cls.authority}\nkeyfile {cls.folder / 'broker.key'}\n",
                          encoding="utf-8")
        broker = subprocess.Popen([shutil.which("mosquitto"), "-c", str(config)], stdout=subprocess.DEVNULL,
                                  stderr=subprocess.DEVNULL)
        cls.addClassCleanup(broker.wait, 10)
        cls.addClassCleanup(broker.terminate)
        end = time.monotonic() + 10
        while subprocess.run(cls.client("mosquitto_pub", SERVER) + ["-t", "nexuswave/probe/node/command", "-m", "x"],
                             capture_output=True).returncode != 0:
            assert time.monotonic() < end, "the broker did not start"
            time.sleep(0.2)

    @classmethod
    def certificate(cls, name: str) -> str:
        path = cls.folder / f"{name}.crt"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", f"/CN={name}",
                        "-addext", "subjectAltName=IP:127.0.0.1", "-keyout", str(cls.folder / f"{name}.key"),
                        "-out", str(path)], check=True, capture_output=True)
        return str(path)

    @classmethod
    def client(cls, program: str, name: str) -> list[str]:
        return [program, "-h", "127.0.0.1", "-p", str(cls.port), "--cafile", cls.authority, "-u", name,
                "-P", cls.passwords[name], "-q", "1"]

    def server_listens(self) -> Lines:
        heard = Lines(self.client("mosquitto_sub", SERVER) + ["-t", "nexuswave/#", "-F", "%t %p"])
        self.addCleanup(heard.close)
        # The subscription is in place once the server hears itself.
        self.publish("nexuswave/probe/node/command", "ready")
        end = time.monotonic() + 10
        while True:
            try:
                heard.wait_for(lambda line: line.endswith(" ready"), 0.5)
                return heard
            except AssertionError:
                assert time.monotonic() < end
                self.publish("nexuswave/probe/node/command", "ready")

    def publish(self, topic: str, payload: str, *more: str) -> None:
        subprocess.run(self.client("mosquitto_pub", SERVER) + ["-t", topic, "-m", payload, *more], check=True, timeout=10)

    def node(self, password: str | None = None, ca: str | None = None, scheme: str = "mqtts",
             readings: str = "") -> Lines:
        env = dict(os.environ, NX_USER=NODE, NX_PASSWORD=self.passwords[NODE] if password is None else password,
                   NX_CA=ca or self.authority, NX_READINGS=readings)
        twin = Lines([str(self.twin), NODE, scheme, str(self.port)], env)
        self.addCleanup(twin.close)
        return twin

    def order(self, request: str, name: str, destination: str = NODE, ahead_ms: int = 30000) -> str:
        expires = int(time.time() * 1000) + ahead_ms
        return json.dumps({"schema_version": "0.0.1", "msg_type": "node.command", "msg_id": request, "timestamp_ms": 1,
                           "source": SERVER, "destination": destination, "expires_ms": expires,
                           "payload": {"request_id": request, "name": name, "expires_ms": expires}})

    @staticmethod
    def message(line: str) -> tuple[str, dict]:
        topic, _, payload = line.partition(" ")
        return topic, json.loads(payload)

    def results(self, heard: Lines, request: str, count: int) -> list[tuple[str, str]]:
        found = []
        while len(found) < count:
            line = heard.wait_for(lambda text: f'"correlation_id":"{request}"' in text)
            topic, message = self.message(line)
            self.assertEqual(topic, f"nexuswave/{NODE}/node/command/result")
            self.assertEqual(message["source"], NODE)
            found.append((message["result"], message["payload"].get("reason", "")))
        return found

    def test_a_node_reports_and_answers_orders_over_tls(self) -> None:
        heard = self.server_listens()
        twin = self.node()
        topics = []
        while len(topics) < 3:
            topics.append(self.message(heard.wait_for(lambda text: text.startswith(f"nexuswave/{NODE}/")))[0])
        self.assertEqual(topics, [f"nexuswave/{NODE}/{name}" for name in
                                  ("node/capabilities/report", "state/heartbeat", "node/health/report")])
        where = f"nexuswave/{NODE}/node/command"
        self.publish(where, self.order("r1", "identify"))
        self.assertEqual(self.results(heard, "r1", 1), [("done", "")])
        self.publish(where, self.order("r2", "transmitter.start"))
        self.assertEqual(self.results(heard, "r2", 1), [("nack", "unsupported_order")])
        self.publish(where, self.order("r3", "identify", ahead_ms=-1))
        self.assertEqual(self.results(heard, "r3", 1), [("nack", "expired")])
        self.publish(where, self.order("r4", "identify", destination=OTHER))
        self.publish(where, "not an order")
        self.publish(where, self.order("r5", "restart"))
        self.assertEqual(self.results(heard, "r5", 2), [("ack", ""), ("done", "")])
        twin.wait_for(lambda line: line == "restart")
        self.publish(where, self.order("r5", "restart"))
        self.assertEqual(self.results(heard, "r5", 2), [("ack", ""), ("done", "")])
        self.assertNotIn("restart", twin.drain(1.0))
        self.assertFalse([line for line in heard.drain(0.2) if '"correlation_id":"r4"' in line])

    def test_readings_go_out_only_when_a_period_is_set(self) -> None:
        heard = self.server_listens()
        silent = self.node()
        heard.wait_for(lambda text: text.startswith(f"nexuswave/{NODE}/node/health/report"))
        time.sleep(2.0)
        late = heard.drain(0.2)
        self.assertFalse([line for line in late if "/audio/" in line or f"{NODE}/chain " in line])
        silent.close()
        where = f"nexuswave/{NODE}/chain"
        # Only the node itself may clear what it retained.
        self.addCleanup(subprocess.run, self.client("mosquitto_pub", NODE) + ["-t", where, "-n", "-r"], check=True, timeout=10)
        twin = self.node(readings="1000")
        topic, message = self.message(heard.wait_for(lambda text: text.startswith(f"nexuswave/{NODE}/audio/")))
        self.assertEqual((topic, message["msg_type"]), (f"nexuswave/{NODE}/audio/mpx/status", "audio.mpx.status"))
        self.assertEqual(message["payload"], {"node_id": NODE, "simulated": True,
                                              "metrics": {"level_dbfs": -12.5, "clock_drift_ppm": 3}})
        _, status = self.message(heard.wait_for(lambda text: text.startswith(where + " ")))
        self.assertEqual(status["node_id"], NODE)
        self.assertLess(abs(status["updated_ms"] - time.time() * 1000), 10000)
        twin.close()

    def test_a_retained_order_is_not_carried_out(self) -> None:
        where = f"nexuswave/{NODE}/node/command"
        self.publish(where, self.order("old", "restart"), "-r")
        self.addCleanup(lambda: self.publish(where, "", "-r"))
        heard = self.server_listens()
        twin = self.node()
        heard.wait_for(lambda text: text.startswith(f"nexuswave/{NODE}/node/health/report"))
        time.sleep(1.0)
        self.assertNotIn("restart", twin.drain(0.2))
        self.assertFalse([line for line in heard.drain(0.2) if "/command/result " in line])

    def test_a_wrong_password_or_authority_gives_no_link(self) -> None:
        twin = self.node(password="wrong")
        self.assertNotEqual(twin.wait_for(lambda line: line.startswith("connect ")), "connect 0")
        twin = self.node(ca=self.stranger)
        twin.process.wait(20)
        self.assertNotEqual(twin.process.returncode, 0)
        self.assertNotIn("connect 0", twin.drain(0.2))

    def test_plain_text_and_no_account_are_refused_before_connecting(self) -> None:
        self.assertIn("refused", self.node(scheme="mqtt").wait_for(lambda line: line != ""))
        self.assertIn("refused", self.node(password="").wait_for(lambda line: line != ""))


if __name__ == "__main__":
    unittest.main()
