"""GET /rooms on the game's ThreadingHTTPServer. No separate listener.

The WebSocket subprotocol is host.NNNNNNNN or join.NNNNNNNN. Only the
host link multiplexes wire.h records: uint32 LE channel + record (empty
record = detach). Channel numbers are never reused within a room.
"""
import base64
import hashlib
import ipaddress
import queue
import re
import socket
import ssl
import struct
import threading
import time


FRAME = 8 + 4 * (9 + 30 * 24 + 9 * 128 + 2 * (6 * 5 + 7 * 4))
GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
_lock = threading.Lock()
_rooms = {}


def _same_origin(handler):
    # Compare to the local endpoint too: Host by itself is supplied by the
    # client. A wildcard listener still has a concrete accepted address.
    addr, port = handler.connection.getsockname()[:2]
    ip = ipaddress.ip_address(addr)
    tls = isinstance(handler.connection, ssl.SSLSocket)
    scheme = "https://" if tls else "http://"
    suffix = "" if port == (443 if tls else 80) else f":{port}"
    names = {f"[{ip}]" if ip.version == 6 else str(ip)}
    if ip.is_loopback:
        names.add("localhost")
    headers = handler.headers
    host = headers.get("Host")
    return (headers.get_all("Host") == [host] and
            host in {name + suffix for name in names} and
            headers.get_all("Origin") == [scheme + host])


def _read(stream, size):
    data = stream.read(size)
    if len(data) != size:
        raise EOFError
    return data


def _fragment(stream, maximum):
    op, size = _read(stream, 2)
    # Masked binary/continuation and final control frames only.
    if op not in (0x02, 0x82, 0, 0x80, 0x88, 0x89, 0x8a) or size < 128:
        raise ValueError
    size &= 127
    if size >= 126:
        if size == 127 or op & 8:
            raise ValueError
        size = int.from_bytes(_read(stream, 2), "big")
        if size < 126:
            raise ValueError
    if not (op & 8) and size > maximum:
        raise ValueError
    mask = _read(stream, 4)
    return op, bytes(b ^ mask[i % 4] for i, b in enumerate(_read(stream, size)))


def _records(stream, maximum):
    # A browser may fragment a message, with ping/pong between fragments.
    parts = []
    remaining = maximum
    while True:
        op, data = _fragment(stream, remaining)
        if op & 8:
            yield op, data
            continue
        expected = 0 if parts else 2  # Continuation or new binary message.
        if (op & 15) != expected or len(parts) >= 32:
            raise ValueError
        parts.append(data)
        remaining -= len(data)
        if op & 128:
            yield 0x82, b"".join(parts)
            parts.clear()
            remaining = maximum


def _packet(data, op=0x82):
    size = len(data)
    head = bytes((op, size)) if size < 126 else struct.pack("!BBH", op, 126, size)
    return head + data


class _Peer:
    def __init__(self, conn, channel):
        self.conn = conn
        self.channel = channel
        self.hello = False
        self.out = queue.Queue(8 if channel else 256)
        self.stopped = threading.Event()

    def stop(self):
        self.stopped.set()
        try:
            self.conn.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        try:
            self.out.put_nowait(None)
        except queue.Full:
            pass

    def put(self, data, op=0x82):
        # Never let a stalled guest block a broadcast to the other pilots.
        try:
            self.out.put_nowait(_packet(data, op))
        except queue.Full:
            self.stop()

    def write(self):
        try:
            while not self.stopped.is_set():
                try:
                    packet = self.out.get(timeout=4)
                except queue.Empty:
                    packet = _packet(b"", 0x89)  # Idle lobby heartbeat.
                if packet is None:
                    break
                self.conn.sendall(packet)
                if packet[0] == 0x88:
                    break
        except OSError:
            self.stop()


class _Room:
    def __init__(self, conn):
        self.host = _Peer(conn, 0)
        self.guests = {}
        self.next_id = 1

    def join(self, conn):
        if len(self.guests) >= 7 or self.next_id > 0x7fffffff:
            return None
        peer = _Peer(conn, self.next_id)
        self.guests[self.next_id] = peer
        self.next_id += 1
        return peer

    def route(self, peer, data):
        if peer is self.host:
            if len(data) != 4 and (len(data) != FRAME + 4 or data[4:8] != b"SBF\x02"):
                raise ValueError
            guest = self.guests.get(int.from_bytes(data[:4], "little"))
            if guest:  # Late packets after a departure are harmless.
                if len(data) == 4:
                    guest.stop()
                elif guest.hello:
                    guest.put(data[4:])
            return
        if len(data) != 8:
            raise ValueError
        if not peer.hello:
            if data[:4] != b"SBH\x02" or data[4] > 1 or any(data[5:]):
                raise ValueError
            peer.hello = True
        elif (data[:4] != b"SBI\x02" or max(data[4:7]) > 200 or
              data[7] & 128 or (data[7] & 64 and not data[7] & 8)):
            raise ValueError
        self.host.put(struct.pack("<I", peer.channel) + data)

    def leave(self, key, peer):
        if peer is self.host:
            del _rooms[key]
            for guest in self.guests.values():
                guest.stop()
        else:
            del self.guests[peer.channel]
            if peer.hello:
                self.host.put(struct.pack("<I", peer.channel))
        peer.stop()


def handle(handler):
    handler.close_connection = True
    if handler.path != "/rooms" or handler.command != "GET" or not _same_origin(handler):
        return handler.send_error(403)
    h = handler.headers
    key = h.get("Sec-WebSocket-Key", "")
    protocol = h.get("Sec-WebSocket-Protocol", "")
    match = re.fullmatch(r"(host|join)\.([0-9]{8})", protocol)
    if (not match or h.get("Upgrade", "").lower() != "websocket" or
            "upgrade" not in [s.strip().lower() for s in h.get("Connection", "").split(",")] or
            h.get("Sec-WebSocket-Version") != "13" or
            not re.fullmatch(r"[a-zA-Z0-9+/]{22}==", key)):
        return handler.send_error(400)
    conn = handler.connection
    conn.settimeout(12)
    conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    room_key = (handler.server, match[2])
    peer = None
    with _lock:
        room = _rooms.get(room_key)
        if match[1] == "host":
            if not room and len(_rooms) < 16:
                room = _rooms[room_key] = _Room(conn)
                peer = room.host
        elif room:
            peer = room.join(conn)
    if not peer:
        return handler.send_error(409)
    try:
        accept = base64.b64encode(hashlib.sha1((key + GUID).encode()).digest()).decode()
        handler.protocol_version = "HTTP/1.1"
        handler.send_response(101)
        handler.send_header("Connection", "Upgrade")
        handler.send_header("Upgrade", "websocket")
        handler.send_header("Sec-WebSocket-Accept", accept)
        handler.send_header("Sec-WebSocket-Protocol", protocol)
        handler.end_headers()
        writer = threading.Thread(target=peer.write, daemon=True)
        writer.start()
        opened = time.monotonic()
        for op, data in _records(handler.rfile, 8 if peer.channel else FRAME + 4):
            if peer.stopped.is_set():
                break
            if peer.channel and not peer.hello and time.monotonic() - opened > 8:
                break
            if op == 0x88:
                peer.put(b"", 0x88)
                writer.join(timeout=1)
                break
            if op == 0x89:
                peer.put(data, 0x8a)
            elif op == 0x82:
                with _lock:
                    room.route(peer, data)
    except (EOFError, OSError, ValueError):
        pass
    finally:
        with _lock:
            room.leave(room_key, peer)
