"""Download price history for a list of tickers into data/.

Each file is saved as  data/{period}_{ticker}.csv  with a two-column format
(Date, <ticker>) that matches what the C++ loader expects.

A SHA-256 hash of every file is stored in data/hashes.json.  A ticker is
skipped if its CSV already exists and its hash matches the stored value,
avoiding unnecessary API calls.  Pass --force to bypass the cache.

Usage
-----
    uv run data_downloader.py                      # defaults below
    uv run data_downloader.py AAPL MSFT            # override tickers from CLI
    uv run data_downloader.py --force AAPL MSFT    # ignore cache, re-download
"""

import hashlib
import json
import pathlib
import sys

import pandas as pd
import yfinance as yf

# ── Configuration ──────────────────────────────────────────────────────────────

DEFAULT_TICKERS = ["AAPL", "IBM"]
PERIOD = "1y"
DATA_DIR = pathlib.Path(__file__).parent / "data"
HASHES_FILE = DATA_DIR / "hashes.json"

# ──────────────────────────────────────────────────────────────────────────────


def _cache_key(ticker: str, period: str) -> str:
    return f"{period}_{ticker}"


def _csv_path(ticker: str, period: str) -> pathlib.Path:
    return DATA_DIR / f"{_cache_key(ticker, period)}.csv"


def _sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    h.update(path.read_bytes())
    return h.hexdigest()


def _load_hashes() -> dict:
    if HASHES_FILE.exists():
        return json.loads(HASHES_FILE.read_text())
    return {}


def _save_hashes(hashes: dict) -> None:
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    HASHES_FILE.write_text(json.dumps(hashes, indent=2))


def _fetch(ticker: str, period: str) -> pd.Series:
    raw = yf.download(ticker, period=period, auto_adjust=True, progress=False)["Close"]
    if isinstance(raw, pd.DataFrame):
        raw = raw.squeeze()
    raw.name = ticker
    return raw


def ensure_ticker(
    ticker: str, period: str, hashes: dict, force: bool
) -> tuple[bool, str]:
    """Download ticker if not already cached. Returns (success, status_message)."""
    key = _cache_key(ticker, period)
    csv = _csv_path(ticker, period)

    if not force and csv.exists() and key in hashes and _sha256(csv) == hashes[key]:
        return True, "cached — skipped"

    try:
        prices = _fetch(ticker, period)
        if prices.empty:
            return False, "no data returned from Yahoo Finance"
    except Exception as exc:
        return False, f"download failed: {exc}"

    csv.write_text(prices.to_csv())
    hashes[key] = _sha256(csv)
    _save_hashes(hashes)
    return True, f"{len(prices)} rows  →  {csv}"


def main(tickers: list[str], period: str, force: bool) -> None:
    print(
        f"Downloading {len(tickers)} ticker(s), period={period}"
        + (" [force]\n" if force else "\n")
    )
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    hashes = _load_hashes()
    ok, failed = [], []

    for ticker in tickers:
        success, msg = ensure_ticker(ticker, period, hashes, force)
        status = "✓" if success else "✗"
        print(f"  {status} [{ticker}] {msg}")
        (ok if success else failed).append(ticker)

    print(f"\nDone — {len(ok)} ok, {len(failed)} failed.")
    if failed:
        print(f"Failed tickers: {', '.join(failed)}")
        sys.exit(1)


if __name__ == "__main__":
    args = sys.argv[1:]
    force = "--force" in args
    tickers = [a for a in args if not a.startswith("--")] or DEFAULT_TICKERS
    main(tickers, PERIOD, force)
