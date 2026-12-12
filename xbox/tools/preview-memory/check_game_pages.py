#!/usr/bin/env python3
"""Exercise the installed Xbox Games wall over LAN. Requires Kodi's web server."""
import argparse
import json
from statistics import median
from time import monotonic, sleep
from urllib.request import Request, urlopen


def check(url, cycles):
    def rpc(method, **params):
        payload = {"id": 1, "jsonrpc": "2.0", "method": method, "params": params}
        request = Request(url, json.dumps(payload).encode(), {"Content-Type": "application/json"})
        with urlopen(request, timeout=120) as response:
            reply = json.load(response)
        if "error" in reply:
            raise RuntimeError(f"{method}: {reply['error']}")
        return reply["result"]

    def games(action, **params):
        return rpc("Xbox.Games", action=action, **params)

    first = rpc("Xbox.HomeGames", collection="all")
    total = first["total"]
    if total < 49:
        raise RuntimeError("This check needs a library spanning at least two dashboard pages")
    seen = set()
    times = []
    offset = 0
    while offset < total:
        start = monotonic()
        page = rpc("Xbox.HomeGames", collection="all", offset=offset)
        times.append(1000 * (monotonic() - start))
        if page["total"] != total or not page["items"]:
            raise RuntimeError(f"Collection changed or page is empty at offset {offset}")
        last = page["items"][-1]["id"]
        seen.update(item["id"] for item in page["items"])
        offset += len(page["items"])
    if len(seen) != total:
        raise RuntimeError(f"Expected {total} unique launch IDs, saw {len(seen)}")
    print(f"{total} games, {len(times)} pages, median warm page {median(times):.0f} ms")
    for order in ("play_count", "last_played"):
        result = games("search", sort=order, offset=total - 1, limit=1)
        if result["total"] != total or len(result["games"]) != 1:
            raise RuntimeError(f"Missing final game in {order} order")
    for cycle in range(1, cycles + 1):
        start = monotonic()
        wall = games("show_results", limit=1)
        elapsed = 1000 * (monotonic() - start)
        if wall["total"] != total or games("focus", game_id=last)["game_id"] != last:
            raise RuntimeError("Could not focus the library's final game on the dashboard")
        for action in ("Up", "Up", "Down"):
            rpc("Input." + action)
        status = rpc("Xbox.GetDashboardStatus")
        if status["window_name"] != "programs":
            raise RuntimeError("Games wall closed while browsing")
        rpc("Input.Home")
        for _ in range(20):
            sleep(0.25)
            home = rpc("Xbox.GetDashboardStatus")
            if home["window_name"] == "home":
                break
        else:
            raise RuntimeError("Dashboard did not return to Home")
        print(f"Visit {cycle}: open {elapsed:.0f} ms, "
              f"wall {status['memory']['available_bytes'] // 1024} KiB free, "
              f"Home {home['memory']['available_bytes'] // 1024} KiB free")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("url", help="Xbox JSON-RPC URL, including /jsonrpc")
    parser.add_argument("--cycles", type=int, default=6)
    args = parser.parse_args()
    if args.cycles < 1:
        parser.error("--cycles must be positive")
    check(args.url, args.cycles)
