#!/usr/bin/env bash
# rpc.sh Method '{"param":1}'  -> JSON-RPC to the portable Kodi on 127.0.0.1:8089
curl -s -m 10 -H 'Content-Type: application/json' -d "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"$1\",\"params\":${2:-{\}}}" http://127.0.0.1:8089/jsonrpc; echo
