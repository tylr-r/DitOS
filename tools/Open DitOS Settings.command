#!/usr/bin/env python3
"""Serve only the local web client. Chrome connects directly via Web Serial."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent / 'web'
handler = partial(SimpleHTTPRequestHandler, directory=str(root))
# Keep the same browser origin so channel drafts survive a launcher restart.
try:
    server = ThreadingHTTPServer(('127.0.0.1', 18766), handler)
except OSError as exc:
    sys.exit(f"Could not start DitOS Settings on port 18766. Check for another open window. {exc}")
with server:
    url = f'http://127.0.0.1:{server.server_port}/remote.html?pane=radio#tools'
    print(url, flush=True)
    print('Leave this window open while using DitOS settings. Press Control-C to close it.')
    if '--serve-only' not in sys.argv:
        subprocess.run(['open', '-a', 'Google Chrome', url], check=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
