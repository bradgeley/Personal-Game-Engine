# ServeWeb.py
# Bradley Christensen - 2022-2026
#
# Static file server for the web build. Sends the cross-origin isolation headers that
# SharedArrayBuffer (and so pthreads) needs, and disables caching so rebuilds show up on reload.
#
# Usage: python ServeWeb.py <directory> [port]

import http.server
import functools
import sys


class IsolatedRequestHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".wasm": "application/wasm",
        ".js": "text/javascript",
        ".data": "application/octet-stream",
    }

    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        self.send_header("Cache-Control", "no-store")
        super().end_headers()


def main():
    directory = sys.argv[1] if len(sys.argv) > 1 else "."
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 8000
    handler = functools.partial(IsolatedRequestHandler, directory=directory)
    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), handler)
    print(f"Serving {directory} at http://localhost:{port}/Daley.html", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
