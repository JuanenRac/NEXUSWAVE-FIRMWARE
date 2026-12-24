#!/usr/bin/env python3
"""NEXUSWAVE-FIRMWARE - sends a signed image to a node through its web panel.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

    python tools/send_update.py --host 192.168.1.50 --fingerprint <sha256> --image <image>-app.bin

The fingerprint is the certificate_sha256 that `panel show` prints on the serial port of the node: nothing, the password
included, is sent to a server whose certificate is another one. The password is read from NEXUSWAVE_PANEL_PASSWORD or
asked for. The node needs web_panel 1, update_direct 1 and a panel password; it checks the signature and the version.
"""
from __future__ import annotations

import argparse
import getpass
import hashlib
import http.client
import json
import os
import ssl
import sys
from pathlib import Path

TIMEOUT_S = 120


class PinnedConnection(http.client.HTTPSConnection):
    """HTTPS to the node whose certificate has the given SHA-256. The certificate is its own, so no authority knows it."""

    def __init__(self, host: str, port: int, fingerprint: str) -> None:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        context.check_hostname = False
        context.verify_mode = ssl.CERT_NONE  # replaced by the comparison in connect()
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        super().__init__(host, port, timeout=TIMEOUT_S, context=context)
        self.fingerprint = fingerprint

    def connect(self) -> None:  # also used when the node has closed the connection and it is opened again
        super().connect()
        found = hashlib.sha256(self.sock.getpeercert(binary_form=True)).hexdigest()
        if found != self.fingerprint:
            self.close()
            raise SystemExit(f"not the certificate of the node: {found}")


def fingerprint_of(text: str) -> str:
    value = text.replace(":", "").strip().lower()
    if len(value) != 64 or any(c not in "0123456789abcdef" for c in value):
        raise argparse.ArgumentTypeError("64 hexadecimal digits, as `panel show` prints them")
    return value


def answer_of(response: http.client.HTTPResponse) -> dict:
    text = response.read().decode("utf-8", "replace")
    try:
        data = json.loads(text)
    except ValueError:
        data = {"error": "not_a_panel"}
    if response.status != 200:
        reason = f" ({data['reason']})" if "reason" in data else ""
        raise SystemExit(f"refused: {response.status} {data.get('error', '')}{reason}")
    return data


def send(host: str, port: int, fingerprint: str, password: str, image: bytes, signature: str) -> None:
    header = json.dumps(json.loads(signature), separators=(",", ":"))  # one line: it travels in a header
    connection = PinnedConnection(host, port, fingerprint)
    try:
        connection.request("POST", "/api/login", json.dumps({"password": password}), {"Content-Type": "application/json"})
        response = connection.getresponse()
        cookie = (response.getheader("Set-Cookie") or "").split(";")[0]
        answer_of(response)
        connection.request("POST", "/api/update", image, {
            "Content-Type": "application/octet-stream", "Cookie": cookie, "X-Update-Signature": header})
        answer_of(connection.getresponse())
    finally:
        connection.close()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--host", required=True)
    parser.add_argument("--port", type=int, default=443)
    parser.add_argument("--fingerprint", required=True, type=fingerprint_of)
    parser.add_argument("--image", required=True, type=Path)
    parser.add_argument("--signature", type=Path, help="default: the image name plus .sig.json")
    args = parser.parse_args(argv)
    signature = args.signature or args.image.with_name(args.image.name + ".sig.json")
    password = os.environ.get("NEXUSWAVE_PANEL_PASSWORD") or getpass.getpass("panel password: ")
    try:
        send(args.host, args.port, args.fingerprint, password, args.image.read_bytes(), signature.read_text(encoding="utf-8"))
    except (OSError, ValueError, http.client.HTTPException) as error:
        print(f"not sent or not answered: {error}", file=sys.stderr)
        return 1
    print("accepted: the node restarts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
