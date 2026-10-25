#!/usr/bin/env python3
"""Send Magpie usage snapshots to a HoloCubic over WiFi HTTP.

This bridge reuses the open-source magpie-usage-display companion modules
(MagpieClient / collect_snapshot / encode_snapshot) and only replaces the BLE
transport with a plain HTTP POST to the HoloCubic Magpie APP.

Usage (from the magpie-usage-display repository):

    PYTHONPATH=/path/to/magpie-usage-display/companion \
    python3 tools/magpie_http_bridge.py \
        --device http://192.168.1.50:8081 \
        --interval 15

The HoloCubic endpoint is:

    POST http://<holocubic-ip>:8081/api/magpie
    Content-Type: application/json
    body: the same BLE v4 JSON snapshot used by magpie-usage-display
"""

from __future__ import annotations

import argparse
import asyncio
import sys
import time
import urllib.error
import urllib.request


def post_json(url: str, body: bytes, token: str) -> tuple[int, str]:
    req = urllib.request.Request(url, data=body, method="POST")
    req.add_header("Content-Type", "application/json")
    if token:
        req.add_header("X-Magpie-Token", token)
    with urllib.request.urlopen(req, timeout=8) as resp:
        return resp.status, resp.read().decode("utf-8", "replace")


async def run(args: argparse.Namespace) -> None:
    try:
        from codex_display.magpie_client import MagpieClient
        from codex_display.metrics import collect_snapshot
        from codex_display.protocol import encode_snapshot
    except ImportError as exc:
        print("Cannot import magpie companion modules:", exc, file=sys.stderr)
        print(
            "Run with PYTHONPATH pointing at magpie-usage-display/companion, e.g.\n"
            "  PYTHONPATH=../magpie-usage-display/companion python3 tools/magpie_http_bridge.py \\\n"
            "    --device http://192.168.1.50:8081",
            file=sys.stderr,
        )
        raise SystemExit(2)

    endpoint = args.device.rstrip("/") + "/api/magpie"
    client = MagpieClient(args.magpie_url)
    sequence = 0

    print(f"Magpie API : {args.magpie_url}")
    print(f"HoloCubic  : {endpoint}")
    print(f"interval   : {args.interval}s")

    while True:
        sequence += 1
        try:
            snapshot = await collect_snapshot(client)
            body = encode_snapshot(snapshot, sequence)
            status, text = post_json(endpoint, body, args.token)
            print(
                f"{time.strftime('%H:%M:%S')} seq={sequence} "
                f"{len(body)}B -> {status} {text}"
            )
        except urllib.error.URLError as exc:
            print(f"{time.strftime('%H:%M:%S')} seq={sequence} HTTP error: {exc}")
        except Exception as exc:  # noqa: BLE001 - keep the bridge alive
            print(f"{time.strftime('%H:%M:%S')} seq={sequence} error: {exc}")

        if args.once:
            return
        await asyncio.sleep(args.interval)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Magpie -> HoloCubic HTTP bridge")
    parser.add_argument(
        "--device",
        required=True,
        help="HoloCubic base URL, e.g. http://192.168.1.50:8081 or http://192.168.4.2:8081",
    )
    parser.add_argument(
        "--magpie-url",
        default="http://127.0.0.1:3425",
        help="local Magpie HTTP API (default: %(default)s)",
    )
    parser.add_argument("--interval", type=float, default=15.0)
    parser.add_argument("--token", default="", help="optional X-Magpie-Token value")
    parser.add_argument("--once", action="store_true")
    return parser


if __name__ == "__main__":
    asyncio.run(run(build_parser().parse_args()))
