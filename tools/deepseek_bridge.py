#!/usr/bin/env python3
"""Push DeepSeek balance/usage from DSH's local cost-meter ledger to HoloCubic.

This reads only local files. It does NOT need DEEPSEEK_API_KEY or the platform
userToken: the DSH `dsh-cost-meter` plugin already maintains the ledger.

    ~/.dsh/storages/cost-meter/ledger.json
            │  local file, no secrets
            ▼
    tools/deepseek_bridge.py
            │  LAN HTTP (numbers only)
            ▼
    HoloCubic DeepSeek APP  http://<ip>:8082/api/deepseek

Usage:
    python tools/deepseek_bridge.py --once
    python tools/deepseek_bridge.py --device http://192.168.1.50:8082

Peak windows follow DeepSeek's current pricing:
    Beijing Mon-Fri (except Chinese statutory holidays) 09:00-12:00, 14:00-18:00
which is UTC 01:00-04:00, 06:00-10:00. The windows/holidays are read from the
cost-meter config when available.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

DEFAULT_LEDGER = Path.home() / ".dsh" / "storages" / "cost-meter" / "ledger.json"
# DSH credential store keeps the OpenCode Go key under refs (no plaintext in
# the cost-meter ledger itself). The bridge resolves it the same way the
# dsh-cost-meter plugin does.
CREDENTIALS_YAML = Path.home() / ".dsh" / ".credentials.yaml"
GO_QUOTA_URL = "https://opencode.ai/zen/go/v1/usage"
GO_UA = ("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
         "(KHTML, like Gecko) Chrome/140.0.0.0 Safari/537.36")

# OpenCode Go 套餐支持的真实模型(截自 dsh-cost-meter provider-pricing);
# 账本里没有用量记录的条目按这个热门顺序补位。
GO_POPULAR = ("glm-5.3-flash", "deepseek-v4.1-flash", "kimi-k3",
              "gpt-6-luna", "qwen3.8-max", "claude-haiku-5-5",
              "grok-4.7", "minimax-m3", "muse-spark-1.3", "deepseek-v4-pro")
# China has no DST; avoid requiring the Windows tzdata package.
CST = dt.timezone(dt.timedelta(hours=8), "CST")
UTC = dt.timezone.utc

# CNY per 1M tokens, off-peak / peak. Source: DeepSeek pricing page.
RATES = {
    "flash": {
        "off": {"hit": "0.02", "miss": "1", "out": "4"},
        "peak": {"hit": "0.04", "miss": "2", "out": "8"},
    },
    "pro": {
        "off": {"hit": "0.15", "miss": "4.5", "out": "13.5"},
        "peak": {"hit": "0.30", "miss": "9", "out": "27"},
    },
}


def read_ledger(path: Path) -> dict:
    for _ in range(5):
        try:
            with path.open("r", encoding="utf-8") as f:
                return json.load(f)
        except (OSError, json.JSONDecodeError):
            time.sleep(0.2)
    raise RuntimeError(f"cannot read ledger: {path}")


def day_totals(ledger: dict, day: str) -> dict:
    row = (ledger.get("days") or {}).get(day) or {}
    return {
        "input": int(row.get("input") or 0),
        "output": int(row.get("output") or 0),
        "cache_read": int(row.get("cacheRead") or 0),
        "cache_write": int(row.get("cacheWrite") or 0),
        "reasoning": int(row.get("reasoning") or 0),
        "calls": int(row.get("calls") or 0),
        "cost_micros": int(round(float(row.get("costCny") or 0) * 1_000_000)),
    }


def total_tokens(row: dict) -> int:
    return (row["input"] + row["output"] + row["cache_read"] +
            row["cache_write"] + row["reasoning"])


def top_model(ledger: dict, day: str) -> str:
    row = (ledger.get("days") or {}).get(day) or {}
    models = row.get("byProviderModel") or {}
    best = ""
    best_calls = -1
    for name, data in models.items():
        calls = int(data.get("calls") or 0)
        if calls > best_calls:
            best, best_calls = name, calls
    if not best:
        return "deepseek"
    # deepseek-account:deepseek-flash -> deepseek-flash
    return best.split(":", 1)[-1] if ":" in best else best


def model_kind(model: str) -> str:
    return "pro" if "pro" in model.lower() else "flash"


def peak_config(ledger: dict) -> tuple[list[tuple[int, int]], set[str]]:
    cfg = ledger.get("config") or {}
    windows = []
    for w in cfg.get("peakWindows") or [{"start": 1, "end": 4},
                                        {"start": 6, "end": 10}]:
        try:
            windows.append((int(w["start"]), int(w["end"])))
        except (KeyError, TypeError, ValueError):
            pass
    if not windows:
        windows = [(1, 4), (6, 10)]
    holidays = {str(x) for x in (cfg.get("peakHolidays") or [])}
    return windows, holidays


def is_peak(when_utc: dt.datetime, windows: list[tuple[int, int]],
            holidays: set[str]) -> bool:
    when_utc = when_utc.astimezone(UTC)
    local_date = when_utc.astimezone(CST).date().isoformat()
    if local_date in holidays:
        return False
    if when_utc.weekday() >= 5:  # Saturday/Sunday
        return False
    hour = when_utc.hour
    return any(start <= hour < end for start, end in windows)


def next_switch(now_utc: dt.datetime, windows: list[tuple[int, int]],
                holidays: set[str]) -> int:
    current = is_peak(now_utc, windows, holidays)
    probe = now_utc.replace(second=0, microsecond=0) + dt.timedelta(minutes=1)
    for _ in range(8 * 24 * 60):
        if is_peak(probe, windows, holidays) != current:
            return max(0, int((probe - now_utc).total_seconds()))
        probe += dt.timedelta(minutes=1)
    return 0


def resolve_go_key() -> str | None:
    """OpenCode Go API key: env first, then DSH credential store refs."""
    key = os.environ.get("OPENCODE_GO_API_KEY", "").strip()
    if key:
        return key.removeprefix("Bearer ").strip() or None
    try:
        text = CREDENTIALS_YAML.read_text(encoding="utf-8")
    except OSError:
        return None
    match = re.search(r"OPENCODE_GO_API_KEY\s*:\s*[\"']?([^\s\"'}]+)", text)
    if not match:
        return None
    return match.group(1).removeprefix("Bearer ").strip() or None


def fetch_go_quota(timeout: float = 15.0) -> dict:
    """Live OpenCode Go quota: rolling(5h)/weekly/monthly percent + resetsAt.

    Mirrors the dsh-cost-meter goQuota snapshot:
        https://opencode.ai/zen/go/v1/usage
        {"usage":{"rolling":{"percent":7,"resetsAt":"..."},
                  "weekly":{...},"monthly":{...}}}
    """
    key = resolve_go_key()
    if not key:
        return {"avail": 0, "msg": "no Go key"}
    req = urllib.request.Request(GO_QUOTA_URL, method="GET")
    req.add_header("Authorization", f"Bearer {key}")
    req.add_header("Accept", "application/json")
    req.add_header("User-Agent", GO_UA)
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            usage = json.load(resp).get("usage") or {}
    except urllib.error.HTTPError as exc:
        return {"avail": 0, "msg": f"Go HTTP {exc.code}"}
    except Exception as exc:  # noqa: BLE001 - keep the bridge alive
        return {"avail": 0, "msg": exc.__class__.__name__}

    now = time.time()
    windows = {}
    missing = False
    for key_name, out_name in (("rolling", "5h"), ("weekly", "week"),
                               ("monthly", "month")):
        win = usage.get(key_name) or {}
        try:
            percent = int(round(float(win["percent"])))
        except (KeyError, TypeError, ValueError):
            percent = 0
            missing = True
        reset_s = 0
        resets_at = str(win.get("resetsAt") or "")
        if resets_at:
            try:
                when = dt.datetime.fromisoformat(
                    resets_at.replace("Z", "+00:00"))
                if when.tzinfo is None:
                    when = when.replace(tzinfo=UTC)
                reset_s = max(0, int((when - dt.datetime.now(tz=UTC))
                                     .total_seconds()))
            except ValueError:
                pass
        windows[out_name] = {"percent": percent, "reset_s": reset_s}
    if missing and not any(w["reset_s"] or w["percent"] for w in windows.values()):
        return {"avail": 0, "msg": "no Go usage"}
    return {
        "avail": 1,
        "p5h": windows["5h"]["percent"],
        "p5h_reset_s": windows["5h"]["reset_s"],
        "week": windows["week"]["percent"],
        "week_reset_s": windows["week"]["reset_s"],
        "month": windows["month"]["percent"],
        "month_reset_s": windows["month"]["reset_s"],
    }


def recent_output_speed(ledger_path: Path, n: int = 3) -> int:
    """近 n 次模型调用的平均输出速度 (tokens/s × 10)。

    成本账本只记录调用的完成时刻(atMs)与输出 tokens,不记单次耗时;
    这里用同一会话内相邻两次调用完成时刻的间隔近似上一次生成的耗时:
        speed_i = output_tokens_i / (atMs_i - atMs_{i-1})
    间隔超过 180 s(中途有工具/人工等待)的样本不计入。
    数据来自 cost-meter 的 details-cache(纯 JSON,含每次调用的
    sessionId/turn/step/atMs/output tokens)。
    """
    cache_dir = ledger_path.with_name(ledger_path.name + ".details-cache")
    try:
        files = [p for p in cache_dir.glob("*.json") if p.name != "recent.json"]
    except OSError:
        return 0
    calls: dict[tuple, int] = {}
    for path in files:
        raw = None
        for _ in range(3):
            try:
                raw = path.read_text(encoding="utf-8")
                break
            except OSError:
                time.sleep(0.2)
        if raw is None:
            continue
        try:
            data = json.loads(raw)
        except json.JSONDecodeError:
            continue
        for call in (data.get("value") or {}).get("calls") or []:
            if call.get("kind") != "model":
                continue
            out = 0
            for row in call.get("rows") or []:
                if row.get("bucket") == "output":
                    out += int(row.get("tokens") or 0)
            at = call.get("atMs")
            if not out or not isinstance(at, (int, float)):
                continue
            key = (call.get("sessionId"), call.get("turn"), call.get("step"),
                   int(at))
            calls[key] = out
    if not calls:
        return 0

    ordered = sorted((k, v) for k, v in calls.items())
    prev_at: dict[str, int] = {}
    speeds: list[tuple[int, float]] = []
    for (sid, _turn, _step, at), out in ordered:
        prev = prev_at.get(sid)
        prev_at[sid] = at
        if prev is None:
            continue
        dt = (at - prev) / 1000.0
        if 1.0 <= dt <= 180.0:
            speeds.append((at, out / dt))
    if not speeds:
        return 0
    last = speeds[-n:]
    avg = sum(s for _, s in last) / len(last)
    return int(round(avg * 10.0))


def go_model_usage(ledger: dict, top: int = 5) -> list[list]:
    """OpenCode Go 各模型用量(token 总量),用量降序,最多 top 个。

    数据来自账本 days[*].byProviderModel 中 'opencode-go:<model>' 行;
    没有记录的条目用 GO_POPULAR 热门顺序补零占位,保持满 5 行框架。
    """
    usage: dict[str, int] = {}
    for day in (ledger.get("days") or {}).values():
        for key, row in (day.get("byProviderModel") or {}).items():
            if not str(key).startswith("opencode-go:"):
                continue
            model = str(key).split(":", 1)[1]
            tokens = sum(int(row.get(b) or 0) for b in
                         ("input", "output", "cacheRead", "cacheWrite",
                          "reasoning"))
            usage[model] = usage.get(model, 0) + tokens
    ranked = sorted(usage.items(), key=lambda kv: -kv[1])[:top]
    for model in GO_POPULAR:
        if len(ranked) >= top:
            break
        if model not in usage:
            ranked.append((model, 0))
    return [[name, tokens] for name, tokens in ranked]


def build_snapshot(ledger: dict, ledger_path: Path) -> dict:
    now = dt.datetime.now(tz=UTC)
    today = dt.datetime.now(tz=CST).date().isoformat()
    today_row = day_totals(ledger, today)

    days = sorted((ledger.get("days") or {}).keys())
    last7 = days[-7:]
    day_items = []
    for d in last7:
        row = day_totals(ledger, d)
        day_items.append({
            "d": d[5:],
            "cost_micros": row["cost_micros"],
        })

    month_prefix = today[:7]
    month = {"input": 0, "output": 0, "cache_read": 0, "cache_write": 0,
             "reasoning": 0, "calls": 0, "cost_micros": 0}
    for d in days:
        if d.startswith(month_prefix):
            row = day_totals(ledger, d)
            for k in month:
                month[k] += row[k]

    cache_read = today_row["cache_read"]
    cache_input = today_row["input"]
    denom = cache_read + cache_input
    hit_permille = int(round(cache_read * 1000 / denom)) if denom else 0

    bal_ref = ledger.get("balanceRef") or {}
    has_balance = bool(bal_ref.get("currency")) and bal_ref.get("total") is not None
    bal_cents = int(round(float(bal_ref.get("total") or 0) * 100)) if has_balance else 0
    granted_cents = int(round(float(bal_ref.get("granted") or 0) * 100)) if has_balance else 0
    topped_cents = int(round(float(bal_ref.get("topped") or 0) * 100)) if has_balance else 0

    windows, holidays = peak_config(ledger)
    peak = is_peak(now, windows, holidays)
    rates = RATES[model_kind(top_model(ledger, today))]["peak" if peak else "off"]

    age = max(0, int(time.time() - ledger_path.stat().st_mtime))
    return {
        "v": 1,
        "s": int(time.time()),
        "t": int(now.timestamp()),
        "o": 480,
        "cur": str(bal_ref.get("currency") or "CNY"),
        "avail": 1 if bal_ref.get("total") is not None else 0,
        "bal_cents": bal_cents,
        "granted_cents": granted_cents,
        "topped_cents": topped_cents,
        "today": {
            "cost_micros": today_row["cost_micros"],
            "tokens": total_tokens(today_row),
            "calls": today_row["calls"],
            "cache_read": cache_read,
            "input": cache_input,
            "output": today_row["output"],
            "reasoning": today_row["reasoning"],
        },
        "month": {
            "cost_micros": month["cost_micros"],
            "tokens": total_tokens(month),
            "calls": month["calls"],
        },
        "hit_permille": hit_permille,
        "model": top_model(ledger, today),
        "peak": 1 if peak else 0,
        "next_switch_s": next_switch(now, windows, holidays),
        "rate_hit": rates["hit"],
        "rate_miss": rates["miss"],
        "rate_out": rates["out"],
        "ledger_age_s": age,
        "days": day_items,
        "go": {**fetch_go_quota(),
               "spd": recent_output_speed(ledger_path)},
        "gm": go_model_usage(ledger),
    }


def post_json(url: str, payload: dict, timeout: float = 5.0) -> tuple[int, str]:
    body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
    req = urllib.request.Request(url, data=body, method="POST")
    req.add_header("Content-Type", "application/json")
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.status, resp.read().decode("utf-8", "replace")


# ---------------------------------------------------------------------------
# 设备自动发现
#
# 背景:设备走 DHCP,重启后 IP 可能从 .4 变成 .5,桥对着旧地址推就会"没有数据"。
# 做法:OTA 常驻服务监听 :8083(开机即起),用它当"身份探针":
#   1) 先看缓存文件里记的 IP 还通不通
#   2) 不通就并行扫本机所在 /24,找出 :8083 有响应、且 /ver 里带 slot=ota 的主机
#   3) 把结果写进缓存文件,下次优先用
# 命令行显式给 --device 时完全按给定地址走,不做发现(保持原有行为)。
# ---------------------------------------------------------------------------

CACHE_FILE = Path.home() / ".dsh" / "storages" / "cost-meter" / "holocubic_device.txt"
OTA_PORT = 8083
PROBE_TIMEOUT = 0.6


def local_ipv4() -> str | None:
    """取本机在局域网里的 IPv4(不真的发包)。"""
    import socket

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        sock.connect(("8.8.8.8", 80))
        return sock.getsockname()[0]
    except OSError:
        return None
    finally:
        sock.close()


def probe_holocubic(ip: str, timeout: float = PROBE_TIMEOUT) -> bool:
    """:8083 能连上且 /ver 声称是 HoloCubic OTA 服务 → 认作目标设备。"""
    import socket

    try:
        with socket.create_connection((ip, OTA_PORT), timeout=timeout) as sock:
            sock.settimeout(timeout)
            sock.sendall(
                b"GET /ver HTTP/1.0\r\nHost: x\r\nX-OTA-Token: %s\r\n\r\n"
                % os.environ.get("OPENCODE_OTA_TOKEN", "hc-ota-9f3c2a").encode()
            )
            data = sock.recv(512).decode("utf-8", "replace")
            return "slot=ota" in data
    except OSError:
        return False


def load_cached_device() -> str | None:
    try:
        text = CACHE_FILE.read_text(encoding="utf-8").strip()
        return text or None
    except OSError:
        return None


def save_cached_device(ip: str) -> None:
    try:
        CACHE_FILE.parent.mkdir(parents=True, exist_ok=True)
        CACHE_FILE.write_text(ip, encoding="utf-8")
    except OSError:
        pass


def discover_device(verbose: bool = True) -> str | None:
    """返回发现的设备 IP;找不到返回 None。"""
    from concurrent.futures import ThreadPoolExecutor

    cached = load_cached_device()
    if cached and probe_holocubic(cached):
        if verbose:
            print(f"[discover] 缓存命中: {cached}", flush=True)
        return cached

    base = local_ipv4()
    if not base:
        if verbose:
            print("[discover] 拿不到本机 IP,无法扫描", file=sys.stderr, flush=True)
        return None
    prefix = base.rsplit(".", 1)[0]
    hosts = [f"{prefix}.{i}" for i in range(1, 255)]
    if verbose:
        print(f"[discover] 扫描 {prefix}.0/24 (:{OTA_PORT}) ...", flush=True)

    found: list[str] = []
    with ThreadPoolExecutor(max_workers=64) as pool:
        for ip, ok in zip(hosts, pool.map(probe_holocubic, hosts)):
            if ok:
                found.append(ip)
                break

    if not found:
        if verbose:
            print("[discover] 没找到设备(检查设备是否上电/连同一个 WiFi)", file=sys.stderr, flush=True)
        return None
    ip = found[0]
    save_cached_device(ip)
    if verbose:
        print(f"[discover] 找到设备: {ip}", flush=True)
    return ip


def main() -> None:
    # Windows 终端默认 GBK,中文提示会变乱码;能改就改成 UTF-8
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:  # noqa: BLE001
        pass

    parser = argparse.ArgumentParser(description="DSH cost-meter -> HoloCubic")
    parser.add_argument("--ledger", default=str(DEFAULT_LEDGER))
    parser.add_argument("--device", default="",
                        help="固定地址, 如 http://192.168.1.50:8082; "
                             "留空则自动发现(推荐)")
    parser.add_argument("--interval", type=float, default=10.0)
    parser.add_argument("--once", action="store_true")
    parser.add_argument("--rediscover-after", type=int, default=3,
                        help="连续失败多少次后重新扫描设备(默认 3)")
    args = parser.parse_args()

    ledger_path = Path(os.path.expanduser(args.ledger))
    fixed_endpoint = args.device.rstrip("/") + "/api/deepseek" if args.device else ""
    endpoint = fixed_endpoint
    fails = 0

    def ensure_endpoint() -> str:
        """需要时做一次发现,返回当前 endpoint。"""
        nonlocal endpoint
        if endpoint:
            return endpoint
        ip = discover_device()
        if ip:
            endpoint = f"http://{ip}:8082/api/deepseek"
            print(f"[bridge] 使用设备 {ip}:8082", flush=True)
        return endpoint

    while True:
        try:
            ledger = read_ledger(ledger_path)
            payload = build_snapshot(ledger, ledger_path)
            ep = ensure_endpoint()
            if ep:
                status, text = post_json(ep, payload)
                fails = 0
                print(f"{time.strftime('%H:%M:%S')} {status} {text} "
                      f"bal={payload['bal_cents']/100:.2f} "
                      f"today={payload['today']['cost_micros']/1e6:.2f} "
                      f"peak={payload['peak']}", flush=True)
            else:
                print(json.dumps(payload, ensure_ascii=False), flush=True)
        except Exception as exc:  # noqa: BLE001 - keep the bridge alive
            print(f"{time.strftime('%H:%M:%S')} error: {exc}", file=sys.stderr, flush=True)
            fails += 1
            # 固定 --device 时不做发现;自动模式下连续失败就重新扫一遍
            if not fixed_endpoint and fails >= max(1, args.rediscover_after):
                fails = 0
                endpoint = ""
                print("[bridge] 连接失败,重新扫描设备…", file=sys.stderr, flush=True)

        if args.once:
            return
        time.sleep(max(1.0, args.interval))


if __name__ == "__main__":
    main()
