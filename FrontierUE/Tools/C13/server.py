"""HTTP adapter for the C13 single-machine lab. Never expose a configurable bind address."""
import argparse
import json
import os
import socket
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from directory import Directory

ADDRESS = "127.0.0.1"
LIMIT = 4096


def unique_keys(fields):
    result = dict(fields)
    if len(result) != len(fields):
        raise ValueError("Repeated key")
    return result


class Handler(BaseHTTPRequestHandler):
    server_version = "FrontierLab"
    sys_version = ""
    timeout = 5

    def log_message(self, *_):
        # Never log headers, bodies, request lines or query strings.
        pass

    def send_error(self, code, message=None, explain=None):
        self.respond(code, {"error": "protocol"})

    def respond(self, code, response):
        data = json.dumps(response, separators=(",", ":"), ensure_ascii=True).encode("ascii")
        self.close_connection = True
        self.send_response(code)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Content-Type", "application/json")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Connection", "close")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def serve(self):
        # A close with unread data on Windows can discard the 4xx response.
        # Drain a single bounded body before checking the request's semantics.
        lengths = self.headers.get_all("Content-Length", [])
        raw = None
        if (len(lengths) == 1 and len(lengths[0]) <= 5 and lengths[0].isascii() and lengths[0].isdecimal()
                and self.headers.get("Transfer-Encoding") is None):
            length = int(lengths[0])
            raw = self.rfile.read(length)
            if len(raw) != length:
                return 400, {"error": "body"}
        if (self.headers.get_all("Host") != [f"{ADDRESS}:{self.server.server_port}"]
                or self.headers.get("Origin") is not None
                or self.headers.get("Transfer-Encoding") is not None
                or len(self.headers.get_all("Authorization", [])) > 1):
            return 403, {"error": "local"}
        if self.command == "GET" and self.path == "/health":
            return self.server.directory.request("health", {})
        if self.command != "POST" or not self.path.startswith("/v1/") or self.path == "/v1/health":
            return 404, {"error": "unknown"}
        if (len(self.headers.get_all("Content-Type", [])) != 1
                or self.headers.get_content_type() != "application/json"):
            return 415, {"error": "media"}
        if raw is None:
            return 400, {"error": "length"}
        if len(raw) > LIMIT:
            return 413, {"error": "limit"}
        try:
            data = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_keys)
        except (ValueError, RecursionError):
            return 400, {"error": "body"}
        auth = self.headers.get("Authorization", "")
        token = auth[7:] if auth.startswith("Bearer ") else ""
        return self.server.directory.request(self.path[4:], data, token)

    def do_POST(self):
        try:
            code, response = self.serve()
        except (ConnectionError, socket.timeout):
            return
        except Exception:
            code, response = 500, {"error": "internal"}
        self.respond(code, response)

    do_GET = do_POST


class Lab(ThreadingHTTPServer):
    daemon_threads = False
    allow_reuse_address = False
    # The socketserver default of five drops simultaneous joins on Windows.
    request_queue_size = 32

    def __init__(self, port=0, database=":memory:", *, server_key=None):
        super().__init__((ADDRESS, port), Handler)
        try:
            self.directory = Directory(database, server_key=server_key)
        except Exception:
            super().server_close()
            raise

    def handle_error(self, request, client_address):
        # Disconnected callers must not dump a traceback containing request data.
        pass

    def server_close(self):
        super().server_close()
        self.directory.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=0)
    parser.add_argument("--database", default=":memory:", help="Path to a dedicated C13 SQLite fixture only")
    args = parser.parse_args()
    with Lab(args.port, args.database, server_key=os.environ.pop("FRONTIER_C13_SERVER_KEY", None)) as service:
        print(f"PORT={service.server_port}", flush=True)
        try:
            service.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
