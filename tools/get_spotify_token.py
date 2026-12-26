#!/usr/bin/env python3
"""Run once on a computer to get the Spotify refresh token for B4TOS. Python 3, no packages."""
import base64, json, secrets, urllib.parse, urllib.request, webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer

REDIRECT = "http://127.0.0.1:8888/callback"   # must match the Spotify dashboard exactly
SCOPES = "user-read-currently-playing user-read-playback-state user-modify-playback-state playlist-read-private"

client_id = input("Client ID: ").strip()
client_secret = input("Client secret: ").strip()
state = secrets.token_urlsafe(16)
result = {}


class Callback(BaseHTTPRequestHandler):
    def do_GET(self):
        query = urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query)
        if query.get("state") == [state]:
            result.update({k: v[0] for k, v in query.items()})
        self.send_response(200)
        self.end_headers()
        self.wfile.write(b"Done. Return to the terminal.")

    def log_message(self, *args):
        pass


server = HTTPServer(("127.0.0.1", 8888), Callback)
url = "https://accounts.spotify.com/authorize?" + urllib.parse.urlencode(
    {"client_id": client_id, "response_type": "code", "redirect_uri": REDIRECT,
     "scope": SCOPES, "state": state})
print("If no browser opens, visit:\n" + url)
webbrowser.open(url)
while "code" not in result and "error" not in result:
    server.handle_request()
if "error" in result:
    raise SystemExit("Authorization failed: " + result["error"])

auth = base64.b64encode(f"{client_id}:{client_secret}".encode()).decode()
request = urllib.request.Request(
    "https://accounts.spotify.com/api/token",
    data=urllib.parse.urlencode({"grant_type": "authorization_code", "code": result["code"],
                                 "redirect_uri": REDIRECT}).encode(),
    headers={"Authorization": "Basic " + auth, "Content-Type": "application/x-www-form-urlencoded"})
with urllib.request.urlopen(request) as response:
    print("\nSPOTIFY_REFRESH_TOKEN:\n" + json.load(response)["refresh_token"])
