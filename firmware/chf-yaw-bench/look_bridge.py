"""Local /api/look adapter for the CHF bench variant."""
import argparse
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from urllib.request import Request, urlopen


def angles(body):
    if not isinstance(body, dict) or not body or body.keys() - {"pan", "pitch"}:
        raise ValueError("provide pan and/or pitch")
    limits = {"pan": 60, "pitch": 22}
    for axis, value in body.items():
        if type(value) not in (float, int) or not -limits[axis] <= value <= limits[axis]:
            raise ValueError(f"{axis} outside ±{limits[axis]} degrees")
    if "pitch" in body and body["pitch"] != int(body["pitch"]):
        raise ValueError("pitch must be an integer")
    return body


class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(0.6)

    def respond(self, status, data):
        encoded = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(encoded)))
        self.end_headers()
        self.wfile.write(encoded)

    def exchange(self, command):
        port = self.server.port
        port.reset_input_buffer()
        port.write(command.encode() + b"\n")
        result = port.read_until(b"\n", 96)
        if not result.endswith(b"\n"):
            raise OSError("yaw serial timeout")
        fields = result.decode("ascii").split()
        if not fields or fields[0] not in {"OK", "ERR"}:
            raise OSError("invalid yaw reply")
        return fields

    def do_GET(self):
        if self.path != "/api/yaw/status":
            self.respond(404, {"ok": False})
            return
        try:
            fields = self.exchange("STATUS")
            if len(fields) != 3 or fields[0] != "OK":
                raise OSError("invalid yaw status")
            self.respond(200, {"ok": True, "state": fields[1], "steps": int(fields[2])})
        except (OSError, ValueError) as error:
            self.respond(503, {"ok": False, "error": str(error)})

    def do_POST(self):
        if self.path in ("/api/yaw/home", "/api/yaw/stop"):
            try:
                result = self.exchange("HOME" if self.path.endswith("/home") else "STOP")
                self.respond(200 if result[0] == "OK" else 409,
                             {"ok": result[0] == "OK", "yaw": " ".join(result)})
            except (OSError, ValueError) as error:
                self.respond(503, {"ok": False, "error": str(error)})
            return
        if self.path != "/api/look":
            self.respond(404, {"ok": False})
            return
        try:
            count = int(self.headers.get("Content-Length", "0"))
            if not 1 <= count <= 256:
                raise ValueError("invalid body length")
            request = angles(json.loads(self.rfile.read(count)))
            if "pitch" in request and not self.server.head:
                raise ValueError("configure --head to send pitch")
        except (ValueError, OSError) as error:
            self.respond(400, {"ok": False, "error": str(error)})
            return

        pan_accepted = False
        try:
            if "pan" in request:
                result = self.exchange(f"PAN {round(request['pan'] * 1000)}")
                if result[0] != "OK":
                    self.respond(409, {"ok": False, "yaw": " ".join(result)})
                    return
                pan_accepted = True
            if "pitch" in request:
                pitch = json.dumps({"pitch": request["pitch"], "pitch_only": True}).encode()
                outgoing = Request(self.server.head + "/api/look", data=pitch,
                                   headers={"Content-Type": "application/json"})
                with urlopen(outgoing, timeout=0.4) as response:
                    if json.load(response).get("pitch_only") is not True:
                        raise OSError("head firmware did not confirm pitch-only")
        except (OSError, ValueError) as error:
            if pan_accepted:
                try:
                    self.exchange("STOP")
                except (OSError, ValueError):
                    pass  # The controller lease still expires.
            self.respond(503, {"ok": False, "error": str(error), "pan_accepted": pan_accepted})
            return
        self.respond(200, {"ok": True, "pan_accepted": pan_accepted})


def main():
    import serial

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("serial_port")
    parser.add_argument("--listen", type=int, default=8765)
    parser.add_argument("--head", default="", help="car-bot head origin, e.g. http://192.168.1.20")
    args = parser.parse_args()
    with serial.Serial(args.serial_port, 115200, timeout=0.2, write_timeout=0.2) as port:
        with HTTPServer(("127.0.0.1", args.listen), Handler) as server:
            server.port = port
            server.head = args.head.rstrip("/")
            server.serve_forever()


if __name__ == "__main__":
    main()
