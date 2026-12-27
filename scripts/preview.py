"""Serve the static website on loopback for review from a project checkout."""

import argparse
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from time import monotonic

WEB = Path(__file__).resolve().parents[1] / "web"


class Preview(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(WEB), **kwargs)

    def list_directory(self, path):
        self.send_error(404)

    def send_head(self):
        path = Path(self.translate_path(self.path)).resolve()
        if not path.is_relative_to(WEB) or any(
            p.startswith(".") for p in path.relative_to(WEB).parts
        ):
            self.send_error(404)
            return None
        self.server.last_visit = monotonic()
        return super().send_head()

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        super().end_headers()

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8080)
    options = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", options.port), Preview) as server:
        server.timeout = 3
        server.last_visit = monotonic()
        print(f"http://127.0.0.1:{server.server_port}/", flush=True)
        while monotonic() - server.last_visit < 12 * 3600:
            server.handle_request()
