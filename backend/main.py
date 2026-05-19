"""
ClaudeMeter Backend — FastAPI

Reads the Claude Code OAuth token from ~/.claude/.credentials.json
(subscription-based, NOT the API key).
Polls api.anthropic.com for rate-limit headers (cached 5 min).
Serves usage data to the ESP32 via JWT-protected endpoints.

How to run (direct):
    cp .env.example .env   # fill in JWT_SECRET, DEVICE_REGISTER_TOKEN
    pip install -r requirements.txt
    uvicorn main:app --host 0.0.0.0 --port 8080

How to run (Docker):
    docker-compose up -d
"""

from __future__ import annotations
import os, json, time, jwt, httpx
from dotenv import load_dotenv
load_dotenv()
from datetime import datetime, timezone
from pathlib import Path
from fastapi import FastAPI, Depends, HTTPException, Request
from fastapi.security import HTTPBearer, HTTPAuthorizationCredentials

app = FastAPI(title="ClaudeMeter Backend")
security = HTTPBearer()

# ── Config ────────────────────────────────────────────────────────────
CREDENTIALS_PATH  = Path(os.getenv("CLAUDE_CREDENTIALS", str(Path.home() / ".claude" / ".credentials.json")))
JWT_SECRET        = os.environ["JWT_SECRET"]
DEVICE_REG_TOKEN  = os.environ["DEVICE_REGISTER_TOKEN"]
# Smallest/cheapest model — minimises quota impact of the poll call
CLAUDE_MODEL      = os.getenv("CLAUDE_MODEL", "claude-haiku-4-5-20251001")
CACHE_TTL         = int(os.getenv("CACHE_TTL", "300"))  # seconds

# ── Token management ──────────────────────────────────────────────────
_token_cache: dict = {"access": "", "refresh": "", "expires_at_ms": 0}

def _read_credentials() -> None:
    """Load token from ~/.claude/.credentials.json into _token_cache."""
    global _token_cache
    try:
        raw = json.loads(CREDENTIALS_PATH.read_text())
        oauth = raw.get("claudeAiOauth", raw)   # handle both top-level and nested
        _token_cache["access"]       = oauth.get("accessToken", "")
        _token_cache["refresh"]      = oauth.get("refreshToken", "")
        _token_cache["expires_at_ms"]= oauth.get("expiresAt", 0)
    except Exception as e:
        raise RuntimeError(f"Cannot read credentials from {CREDENTIALS_PATH}: {e}\n"
                           "Make sure Claude Code is installed and you have logged in once.")

def _token_expired() -> bool:
    exp = _token_cache["expires_at_ms"]
    if exp == 0:
        return False  # unknown, assume valid
    # expiresAt is in milliseconds
    return (exp / 1000) < (time.time() + 300)  # treat as expired if < 5 min left

async def _refresh_token() -> bool:
    """
    Try to refresh the OAuth token using the stored refresh_token.
    Claude Code uses standard OAuth2 refresh grant against claude.ai.
    Falls back gracefully — if this fails, the old token may still work.
    """
    rt = _token_cache.get("refresh", "")
    if not rt:
        return False
    try:
        async with httpx.AsyncClient(timeout=10) as c:
            r = await c.post(
                "https://claude.ai/api/auth/oauth/token",
                data={
                    "grant_type":    "refresh_token",
                    "refresh_token": rt,
                },
                headers={"Content-Type": "application/x-www-form-urlencoded"},
            )
        if r.status_code != 200:
            return False
        body = r.json()
        new_access  = body.get("access_token", "")
        new_refresh = body.get("refresh_token", rt)  # keep old if not rotated
        expires_in  = body.get("expires_in", 86400)   # seconds
        if not new_access:
            return False

        # Update in-memory cache FIRST — before any file I/O that could fail.
        # Docker mounts credentials read-only (:ro), so the write below may
        # raise PermissionError. Updating the cache first ensures the refreshed
        # token is actually used even when persistence is unavailable.
        _token_cache["access"]        = new_access
        _token_cache["refresh"]       = new_refresh
        _token_cache["expires_at_ms"] = int((time.time() + expires_in) * 1000)
        print("[token] Refreshed successfully")

        # Try to persist back so the Claude Code CLI stays in sync.
        try:
            raw = json.loads(CREDENTIALS_PATH.read_text())
            oauth = raw.get("claudeAiOauth", raw)
            oauth["accessToken"]  = new_access
            oauth["refreshToken"] = new_refresh
            oauth["expiresAt"]    = int((time.time() + expires_in) * 1000)
            if "claudeAiOauth" in raw:
                raw["claudeAiOauth"] = oauth
            else:
                raw = oauth
            CREDENTIALS_PATH.write_text(json.dumps(raw, indent=2))
            print("[token] Credentials file updated")
        except PermissionError:
            print("[token] Read-only credentials mount — refreshed in memory only")
        except Exception as e:
            print(f"[token] Failed to persist credentials: {e}")

        return True
    except Exception as e:
        print(f"[token] Refresh failed: {e}")
        return False

async def _get_access_token() -> str:
    """Return a valid access token, refreshing if needed."""
    if not _token_cache["access"]:
        _read_credentials()
    if _token_expired():
        print("[token] Access token expiring soon — refreshing...")
        ok = await _refresh_token()
        if not ok:
            # Re-read file — maybe Claude Code already refreshed it
            _read_credentials()
    return _token_cache["access"]

# ── Claude API call ───────────────────────────────────────────────────
_cache: dict = {"data": None, "ts": 0.0}
_status_message: str = "Idle"

async def _fetch_from_claude() -> dict:
    token = await _get_access_token()
    if not token:
        raise RuntimeError("No Claude Code OAuth token available")

    async with httpx.AsyncClient(timeout=15) as c:
        r = await c.post(
            "https://api.anthropic.com/v1/messages",
            headers={
                "Authorization":    f"Bearer {token}",
                "anthropic-version": "2023-06-01",
                "content-type":     "application/json",
            },
            json={
                "model":      CLAUDE_MODEL,
                "max_tokens": 1,
                "messages":   [{"role": "user", "content": "1"}],
            },
        )

    if r.status_code == 401:
        # Token rejected — force re-read and log
        _read_credentials()
        raise RuntimeError("OAuth token rejected (401) — please run `claude` once to refresh login")

    h = r.headers

    def hf(k: str) -> float:
        try: return float(h.get(k, "0"))
        except: return 0.0

    def hi(k: str) -> int:
        try: return int(h.get(k, "0"))
        except: return 0

    body = r.json() if r.status_code < 500 else {}
    return {
        "session_5h": {
            "utilization": hf("anthropic-ratelimit-unified-5h-utilization"),
            "remaining":   hi("anthropic-ratelimit-unified-5h-remaining"),
            "reset_at":    h.get("anthropic-ratelimit-unified-5h-reset", ""),
        },
        "weekly": {
            "utilization": hf("anthropic-ratelimit-unified-weekly-utilization"),
            "remaining":   hi("anthropic-ratelimit-unified-weekly-remaining"),
            "reset_at":    h.get("anthropic-ratelimit-unified-weekly-reset", ""),
        },
        "model":      body.get("model", CLAUDE_MODEL),
        "api_status": "ok" if r.status_code < 400 else "error",
        "http_status": r.status_code,
    }

# ── JWT helpers ───────────────────────────────────────────────────────
def _verify_jwt(creds: HTTPAuthorizationCredentials = Depends(security)):
    try:
        return jwt.decode(creds.credentials, JWT_SECRET, algorithms=["HS256"])
    except jwt.ExpiredSignatureError:
        raise HTTPException(401, "Token expired")
    except jwt.InvalidTokenError:
        raise HTTPException(401, "Invalid token")

def _minutes_until(iso: str) -> int:
    if not iso:
        return -1
    try:
        dt = datetime.fromisoformat(iso.replace("Z", "+00:00"))
        return max(0, int((dt - datetime.now(timezone.utc)).total_seconds() / 60))
    except Exception:
        return -1

# ── Routes ────────────────────────────────────────────────────────────
@app.post("/api/devices/register")
async def register_device(request: Request):
    body = await request.json()
    if body.get("register_token") != DEVICE_REG_TOKEN:
        raise HTTPException(403, "Invalid registration token")
    device_id = body.get("device_id", "esp32")
    token = jwt.encode(
        {"sub": device_id, "iat": int(time.time())},
        JWT_SECRET, algorithm="HS256",
    )
    return {"token": token, "device_id": device_id}


@app.get("/api/usage")
async def get_usage(_=Depends(_verify_jwt)):
    global _cache
    now = time.time()

    if _cache["data"] is None or (now - _cache["ts"]) > CACHE_TTL:
        try:
            _cache["data"] = await _fetch_from_claude()
            _cache["ts"]   = now
            print(f"[cache] Refreshed at {datetime.now().strftime('%H:%M:%S')}")
        except Exception as e:
            print(f"[cache] Fetch error: {e}")
            if _cache["data"] is None:
                raise HTTPException(503, str(e))
            # serve stale data on error

    d   = _cache["data"]
    s5  = d["session_5h"]
    wk  = d["weekly"]
    age = int(now - _cache["ts"])
    wk_mins = _minutes_until(wk["reset_at"])

    return {
        "session_5h": {
            "utilization":       round(s5["utilization"], 4),
            "remaining":         s5["remaining"],
            "resets_in_minutes": _minutes_until(s5["reset_at"]),
        },
        "weekly": {
            "utilization":    round(wk["utilization"], 4),
            "remaining":      wk["remaining"],
            "resets_in_days":  max(0, wk_mins // 1440)          if wk_mins >= 0 else -1,
            "resets_in_hours": max(0, (wk_mins % 1440) // 60)  if wk_mins >= 0 else -1,
        },
        "claude_status":      _status_message,
        "api_status":         d.get("api_status", "ok"),
        "cached_age_seconds": age,
        "updated_at":         datetime.fromtimestamp(_cache["ts"], tz=timezone.utc).isoformat(),
    }


@app.post("/api/status")
async def set_status(request: Request, _=Depends(_verify_jwt)):
    """
    Claude Code hooks can POST here to show live activity on the display.
    Example hook body:  {"message": "Thinking"}
    Useful states: Thinking | Writing | Idle | Paused | Rate limited
    """
    global _status_message
    body = await request.json()
    _status_message = str(body.get("message", "Idle"))[:48]
    return {"ok": True, "status": _status_message}


@app.get("/api/health")
async def health():
    try:
        _read_credentials()
        has_token = bool(_token_cache["access"])
        exp_ms = _token_cache["expires_at_ms"]
        token_ok = not _token_expired() if exp_ms else True
    except Exception as e:
        return {"status": "error", "detail": str(e)}
    return {
        "status":     "ok" if has_token and token_ok else "warn",
        "has_token":  has_token,
        "token_valid": token_ok,
        "time":       datetime.now(timezone.utc).isoformat(),
    }


# ── Startup ───────────────────────────────────────────────────────────
@app.on_event("startup")
async def startup():
    print(f"[startup] Reading credentials from {CREDENTIALS_PATH}")
    try:
        _read_credentials()
        print(f"[startup] Token loaded, expires_at_ms={_token_cache['expires_at_ms']}")
    except Exception as e:
        print(f"[startup] WARNING: {e}")
