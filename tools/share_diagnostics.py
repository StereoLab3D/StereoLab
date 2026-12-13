#!/usr/bin/env python3
"""StereoLab QR Share diagnostic client (PC on the same Wi-Fi).

Usage:
    python tools/share_diagnostics.py http://192.168.1.20:8080/SESSION_TOKEN/

Requires Python 3 standard library only. Pillow is optional and allows a
full JPEG decode check. Leave the StereoLab Share panel open on the 3DS.
"""
import hashlib
import os
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path
from io import BytesIO


def request(url, headers=None, method="GET"):
    req = urllib.request.Request(url, headers=headers or {}, method=method)
    try:
        with urllib.request.urlopen(req, timeout=20) as resp:
            return resp.status, dict(resp.headers.items()), resp.read()
    except urllib.error.HTTPError as e:
        return e.code, dict(e.headers.items()), e.read()


def main():
    if len(sys.argv) < 2:
        print("Usage: python tools/share_diagnostics.py http://3ds-ip:8080/SESSION_TOKEN/")
        return 2
    parsed = urllib.parse.urlsplit(sys.argv[1])
    if parsed.scheme != "http" or not parsed.hostname:
        print("Enter the http:// URL shown on your 3DS sharing panel.")
        return 2
    if not parsed.path.endswith("/") or parsed.path == "/":
        print("Enter the complete session URL, including its final slash.")
        return 2
    base = urllib.parse.urlunsplit((parsed.scheme, parsed.netloc, parsed.path, "", ""))
    print("StereoLab LAN share diagnostic:", parsed.netloc, "(session key omitted)")
    try:
        status, _, page = request(base)
    except Exception as e:
        print("ERROR: Cannot reach the 3DS:", e)
        return 1
    if status != 200 or b"StereoLab Share" not in page:
        print("ERROR: Unexpected landing page status", status)
        return 1
    routes = ["preview.jpg", "download-2d.jpg", "download-original"]
    if b"Download SBS JPEG" in page:
        routes.extend(["sbs-preview.jpg", "download-sbs.jpg"])
    if b"Original AVI" in page:
        routes = ["download-original"]
    outdir = Path("share_diagnostics_out")
    outdir.mkdir(exist_ok=True)
    success = True
    image_dims = {}
    for route in routes:
        try:
            status, headers, data = request(base + route)
            declared = headers.get("Content-Length", "")
            mime = headers.get("Content-Type", "")
            valid_len = declared.isdigit() and int(declared) == len(data)
            jpeg = "jpeg" in mime
            intact_markers = not jpeg or (data.startswith(b"\xff\xd8") and data.endswith(b"\xff\xd9"))
            decoded = "not checked"
            if jpeg and intact_markers:
                try:
                    from PIL import Image
                    with Image.open(BytesIO(data)) as im:
                        im.load()
                        image_dims[route] = im.size
                        decoded = "OK %dx%d" % im.size
                except ImportError:
                    decoded = "Pillow not installed (optional)"
                except Exception as e:
                    decoded = "FAILED: " + str(e)
            good = (status == 200 and valid_len and intact_markers and not decoded.startswith("FAILED"))
            success &= good
            digest = hashlib.sha256(data).hexdigest()
            path = outdir / route
            path.write_bytes(data)
            print(("OK  " if good else "FAIL"), route, "HTTP", status,
                  "bytes", len(data), "claimed", declared,
                  "mime", mime, "SHA256", digest[:16], "decode", decoded)
        except Exception as e:
            success = False
            print("FAIL", route, str(e))
    try:
        route = "download-original"
        status, headers, part = request(base + route, {"Range": "bytes=7-99"})
        good = status == 206 and len(part) == 93 and headers.get("Content-Range", "").startswith("bytes 7-99/")
        success &= good
        print(("OK  " if good else "FAIL"), "Range request", "HTTP", status, "bytes", len(part))
    except Exception as e:
        success = False
        print("FAIL Range request:", e)
    if "preview.jpg" in image_dims and "download-sbs.jpg" in image_dims:
        lw, lh = image_dims["preview.jpg"]
        sw, sh = image_dims["download-sbs.jpg"]
        print("SBS dimensions:", (sw, sh), "/ 2D:", (lw, lh),
              "(companion 2D JPG and MPO eye may differ)")
    print("Downloaded files saved to:", outdir.resolve())
    print("RESULT:", "PASSED" if success else "SOME CHECKS FAILED")
    return 0 if success else 1


if __name__ == "__main__":
    sys.exit(main())
