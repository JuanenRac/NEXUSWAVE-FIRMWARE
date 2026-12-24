"""NEXUSWAVE-FIRMWARE - the script that sends an image, against a stand-in for the panel over HTTPS.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

Needs the openssl program for the certificate of the stand-in; skipped without it.
"""
from __future__ import annotations

import hashlib
import json
import os
import shutil
import ssl
import subprocess
import sys
import tempfile
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import send_update  # noqa: E402

PASSWORD = "correct horse 42"


class Panel(BaseHTTPRequestHandler):
    seen: list = []

    def do_POST(self) -> None:  # noqa: N802 (the name http.server asks for)
        body = self.rfile.read(int(self.headers["Content-Length"]))
        self.seen.append((self.path, dict(self.headers), body))
        status, answer, cookie = 200, {}, None
        if self.path == "/api/login":
            if json.loads(body)["password"] == PASSWORD:
                cookie = "nxs=abc; Path=/; Secure"
            else:
                status, answer = 401, {"error": "wrong_password"}
        elif self.headers["Cookie"] != "nxs=abc":
            status, answer = 401, {"error": "sign_in"}
        data = json.dumps(answer).encode()
        self.send_response(status)
        if cookie:
            self.send_header("Set-Cookie", cookie)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *args) -> None:
        pass


@unittest.skipUnless(shutil.which("openssl"), "openssl is not installed")
class SendUpdate(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.folder = tempfile.TemporaryDirectory()
        certificate = Path(cls.folder.name) / "cert.pem"
        key = Path(cls.folder.name) / "key.pem"
        # a configuration left in the environment by another program may name a file that is not there
        environment = {name: value for name, value in os.environ.items() if name != "OPENSSL_CONF"}
        subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes",
                        "-keyout", str(key), "-out", str(certificate), "-days", "1", "-subj", "/CN=node-1"],
                       check=True, capture_output=True, env=environment)
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(certificate, key)
        cls.fingerprint = hashlib.sha256(ssl.PEM_cert_to_DER_cert(certificate.read_text())).hexdigest()
        cls.server = HTTPServer(("127.0.0.1", 0), Panel)
        cls.server.socket = context.wrap_socket(cls.server.socket, server_side=True)
        cls.server.handle_error = lambda *args: None  # a client that hangs up is part of the test
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls) -> None:
        cls.server.shutdown()
        cls.server.server_close()
        cls.folder.cleanup()

    def setUp(self) -> None:
        Panel.seen.clear()

    def send(self, fingerprint: str, password: str) -> None:
        send_update.send("127.0.0.1", self.server.server_address[1], fingerprint, password, b"image bytes",
                         '{\n  "schema": "nexuswave-fw-update/1"\n}\n')

    def test_signs_in_and_sends_the_image_with_its_signature_on_one_line(self) -> None:
        self.send(self.fingerprint, PASSWORD)
        self.assertEqual([path for path, _, _ in Panel.seen], ["/api/login", "/api/update"])
        _, headers, body = Panel.seen[1]
        self.assertEqual(body, b"image bytes")
        self.assertEqual(headers["X-Update-Signature"], '{"schema":"nexuswave-fw-update/1"}')
        self.assertEqual(headers["Content-Type"], "application/octet-stream")

    def test_another_certificate_receives_nothing(self) -> None:
        with self.assertRaises(SystemExit):
            self.send("0" * 64, PASSWORD)
        self.assertEqual(Panel.seen, [])

    def test_a_refusal_ends_it_before_the_image(self) -> None:
        with self.assertRaises(SystemExit):
            self.send(self.fingerprint, "wrong")
        self.assertEqual(len(Panel.seen), 1)


if __name__ == "__main__":
    unittest.main()
