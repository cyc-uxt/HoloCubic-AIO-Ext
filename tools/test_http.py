#!/usr/bin/env python3
"""Post a fake Magpie v4 snapshot to HoloCubic for UI testing.

No dependencies (urllib only).

    python3 tools/test_http.py --device http://192.168.1.50:8081 --interval 5
"""

from __future__ import annotations

import argparse
import json
import time
import urllib.error
import urllib.request

SNAPSHOT = {
    "v": 4,
    "s": 1,
    "t": 1792426620,
    "o": 480,
    "r": 93,
    "u": 300,
    "q": 7200,
    "d": 27233,
    "w": 190000,
    "f": 65,
    "z": 4,
    "y": 938,
    "l": 1200,
    "m": "gpt-5.6-sol",
    "h": 200,
    "n": 9684,
    "b": 0,
    "x": [
        42,
        938,
        6140000,
        5532000,
        26356000,
        3535000,
        710000,
        856,
        "trae/gpt-5.6-sol",
        571,
    ],
}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--device", required=True, help="e.g. http://192.168.1.50:8081")
    parser.add_argument("--interval", type=float, default=5.0)
    parser.add_argument("--token", default="")
    parser.add_argument("--once", action="store_true")
    args = parser.parse_args()

    url = args.device.rstrip("/") + "/api/magpie"
    seq = 0
    while True:
        seq += 1
        payload = dict(SNAPSHOT)
        payload["s"] = seq
        body = json.dumps(payload, separators=(",", ":")).encode()
        req = urllib.request.Request(url, data=body, method="POST")
        req.add_header("Content-Type", "application/json")
        if args.token:
            req.add_header("X-Magpie-Token", args.token)
        try:
            with urllib.request.urlopen(req, timeout=5) as resp:
                print(f"{time.strftime('%H:%M:%S')} seq={seq} -> {resp.status} {resp.read().decode()}")
        except urllib.error.URLError as exc:
            print(f"{time.strftime('%H:%M:%S')} seq={seq} -> {exc}")
        if args.once:
            return
        time.sleep(args.interval)


if __name__ == "__main__":
    main()
