"""Exercise a populated Games wall over Kodi JSON-RPC and log memory checkpoints."""
import argparse
import base64
import json
import os
import sys
import time
import urllib.request
from datetime import datetime, timezone


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("endpoint", help="Xbox JSON-RPC URL, including /jsonrpc")
    parser.add_argument("--cycles", type=int, default=10)
    parser.add_argument("--preview-game", required=True, help="game_id with a verified local preview")
    parser.add_argument("--offsets", type=int, nargs="+", default=[196, 503, 1031, 1754, 2780])
    args = parser.parse_args()
    if args.cycles < 1 or min(args.offsets) < 0:
        parser.error("cycles must be positive and offsets must be nonnegative")

    headers = {"Content-Type": "application/json"}
    if "KODI_HTTP_USER" in os.environ:
        login = os.environ["KODI_HTTP_USER"] + ":" + os.environ["KODI_HTTP_PASSWORD"]
        headers["Authorization"] = "Basic " + base64.b64encode(login.encode()).decode()

    def call(method, params=None):
        data = json.dumps({"jsonrpc": "2.0", "id": 1, "method": method, "params": params or {}})
        request = urllib.request.Request(args.endpoint, data.encode(), headers)
        with urllib.request.urlopen(request, timeout=90) as response:
            value = json.load(response)
        if "error" in value:
            raise RuntimeError(value["error"])
        return value["result"]

    def games(action, **params):
        return call("Xbox.Games", {"action": action, **params})

    def focus(game_id):
        result = games("focus", game_id=game_id)
        if result["game_id"].lower() != game_id.lower():
            raise RuntimeError("focus returned a different game")

    def emit(**fields):
        print(json.dumps({"utc": datetime.now(timezone.utc).isoformat(), **fields}), flush=True)

    def sample(cycle, stage, window):
        status = call("Xbox.GetDashboardStatus")
        if status["window_name"] != window:
            raise RuntimeError(f"expected {window}, saw {status['window_name']}")
        emit(cycle=cycle, stage=stage, window=window, available_bytes=status["memory"]["available_bytes"],
             uptime_seconds=status["kodi_uptime_seconds"])

    library = games("search", limit=1)
    if max(args.offsets) >= library["total"]:
        parser.error(f"offsets must be below the library count of {library['total']}")
    targets = [games("search", limit=1, offset=i)["games"][0]["game_id"] for i in args.offsets]
    emit(stage="start", total=library["total"], offsets=args.offsets)
    for cycle in range(args.cycles):
        try:
            wall = games("show_results", limit=1)
            if wall["total"] != library["total"]:
                raise RuntimeError("library count changed during the run")
            sample(cycle, "open", "programs")
            focus(args.preview_game)
            time.sleep(4)
            sample(cycle, "preview dwell", "programs")
            focus(targets[cycle % len(targets)])
            time.sleep(2)
            sample(cycle, "page landing", "programs")
            for direction in ("Down", "Right", "Up", "Left"):
                call("Input." + direction)
                time.sleep(0.2)
            call("Input.Home")
            time.sleep(2)
            sample(cycle, "return", "home")
        except Exception as error:
            emit(cycle=cycle, stage="failure", error=str(error))
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
