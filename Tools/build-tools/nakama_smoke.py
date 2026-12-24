#!/usr/bin/env python3
"""Nakama REST auth smoke (local dev server only).

Registers (or logs into) a throwaway dev account via the HTTP gateway and prints
pass/fail only — never prints tokens or the server key.
Usage: python Tools/build-tools/nakama_smoke.py [base_url] [server_key]
Defaults: http://127.0.0.1:7350 , key from NAKAMA_SERVER_KEY env or 'defaultkey' (local .env.example value).
"""
import base64
import json
import os
import sys
import urllib.request
import urllib.error

BASE = sys.argv[1] if len(sys.argv) > 1 else "http://127.0.0.1:7350"
KEY = sys.argv[2] if len(sys.argv) > 2 else os.environ.get("NAKAMA_SERVER_KEY", "defaultkey")
EMAIL = "phase2-smoke@livingfrontier.local"
PASSWORD = "phase2-smoke-password"


def post(path, payload):
    req = urllib.request.Request(
        BASE + path,
        data=json.dumps(payload).encode(),
        headers={
            "Content-Type": "application/json",
            "Authorization": "Basic " + base64.b64encode(f"{KEY}:".encode()).decode(),
        },
        method="POST",
    )
    with urllib.request.urlopen(req, timeout=15) as resp:
        return resp.status, json.loads(resp.read().decode() or "{}")


def main():
    try:
        status, body = post("/v2/account/authenticate/email?create=true", {"email": EMAIL, "password": PASSWORD})
        token = body.get("token", "")
        user_id = (body.get("user") or {}).get("id", "")
        ok = status == 200 and bool(token)
        print(f"NAKAMA_AUTH_SMOKE: {'PASS' if ok else 'FAIL'} status={status} token_present={bool(token)} user_id_present={bool(user_id)}")
        return 0 if ok else 1
    except urllib.error.HTTPError as e:
        print(f"NAKAMA_AUTH_SMOKE: FAIL http={e.code}")
        return 1
    except Exception as e:
        print(f"NAKAMA_AUTH_SMOKE: FAIL {type(e).__name__}: {e}")
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
