"""Loopback-only transport checks. Run: python3 -B web/rooms_test.py"""
import base64
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import threading
import unittest

import rooms


class Handler(BaseHTTPRequestHandler):
    do_GET = rooms.handle

    def log_message(self, *args):
        pass


class Client:
    def __init__(self, address):
        self.sock = socket.create_connection(address, timeout=3)
        self.stream = self.sock.makefile("rb")

    def close(self):
        self.stream.close()
        self.sock.close()

    def send(self, data, op=0x82):
        mask = os.urandom(4)
        n = len(data)
        head = bytes([op, n | 128]) if n < 126 else struct.pack("!BBH", op, 254, n)
        self.sock.sendall(head + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data)))

    def read(self):
        head = self.stream.read(2)
        if not head:
            return None
        op, n = head
        if op == 0x88 and not n:
            return None
        if op != 0x82 or n > 126:
            raise ValueError("expected unmasked binary record")
        if n == 126:
            n = int.from_bytes(self.stream.read(2), "big")
        return self.stream.read(n)


HELLO = b"SBH\x02\x01\0\0\0"
INPUT = b"SBI\x02\x64\x00\xc8\x49"


class RoomsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        cls.thread = threading.Thread(target=cls.server.serve_forever)
        cls.thread.start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.thread.join()
        cls.server.server_close()

    def connect(self, protocol, expected=101, origin=None, host=None):
        address = self.server.server_address
        c = Client(address)
        self.addCleanup(c.close)
        host = host or "%s:%d" % address
        origin = origin or "http://" + host
        c.sock.sendall((
            f"GET /rooms HTTP/1.1\r\nHost: {host}\r\nOrigin: {origin}\r\n"
            "Connection: keep-alive, Upgrade\r\nUpgrade: websocket\r\n"
            f"Sec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\n"
            f"Sec-WebSocket-Protocol: {protocol}\r\nSec-WebSocket-Version: 13\r\n\r\n"
        ).encode())
        status = c.stream.readline()
        self.assertEqual(int(status.split()[1]), expected)
        if expected == 101:
            self.assertTrue(status.startswith(b"HTTP/1.1 "))
            headers = []
            while line := c.stream.readline().strip():
                headers.append(line.decode())
            self.assertIn("Sec-WebSocket-Protocol: " + protocol, headers)
        return c

    def test_eight_pilots(self):
        host = self.connect("host.12345678")
        self.connect("host.12345678", 409)
        guests = []
        for i in range(7):
            guest = self.connect("join.12345678")
            guest.send(HELLO)
            welcome = host.read()
            self.assertEqual(welcome[4:], HELLO)
            channel = welcome[:4]
            guests.append((channel, guest))
            guest.send(INPUT)
            self.assertEqual(host.read(), channel + INPUT)
        self.assertEqual(len({ch for ch, _ in guests}), 7)
        self.connect("join.12345678", 409)
        for i, (ch, guest) in enumerate(guests):
            frame = b"SBF\x02" + struct.pack("<I", i + 1) + bytes(7996 - 8)
            host.send(ch + frame)
            self.assertEqual(guest.read(), frame)
        ch, old = guests.pop()
        old.send(b"", 0x88)
        self.assertEqual(host.read(), ch)
        replacement = self.connect("join.12345678")
        replacement.send(HELLO)
        new = host.read()[:4]
        self.assertNotEqual(ch, new)
        host.send(ch + frame)
        host.send(new)
        self.assertIsNone(replacement.read())
        host.send(b"", 0x88)
        for _, guest in guests:
            self.assertIsNone(guest.read())
        self.connect("join.12345678", 409)

    def test_origin_and_room(self):
        self.connect("host.22222222", 403, origin="http://localhost:1")
        self.connect("host.22222222", 403, host="other.invalid")
        self.connect("join.1234", 400)
        self.connect("join.22222222", 409)

    def test_bad_guest_does_not_end_lobby(self):
        host = self.connect("host.33333333")
        for data, op in [(HELLO, 0x81), (INPUT, 0x82), (HELLO + b"x", 0x82)]:
            bad = self.connect("join.33333333")
            bad.send(data, op)
            self.assertIsNone(bad.read())
        guest = self.connect("join.33333333")
        guest.send(HELLO[:3], 0x02)
        guest.send(HELLO[3:], 0x80)
        channel = host.read()[:4]
        guest.send(INPUT[:7] + b"\x40")  # USE_TAP without USE.
        self.assertEqual(host.read(), channel)
        self.assertIsNone(guest.read())

    @unittest.skipUnless(shutil.which("node"), "Node 22+ required for worker transport check")
    def test_worker_transport(self):
        # Node's WebSocket needs the Origin that browsers attach automatically.
        # Load the actual bridge twice, each with its own worker global.
        run = subprocess.run(["node", "--input-type=module", "-e", """
            import assert from 'node:assert/strict';
            import {once} from 'node:events';
            import {readFileSync} from 'node:fs';
            if (Number(process.versions.node.split('.')[0]) < 22) process.exit(77);
            const location = new URL(process.argv[1]);
            const init = new Function('self','WebSocket', readFileSync('lan.js','utf8'));
            async function pilot(code) {
                const worker = {location};
                init(worker, class extends WebSocket {
                    constructor(url, protocol) {
                        super(url, {protocols: [protocol], headers: {Origin: location.origin}});
                        worker.ws = this;
                    }
                });
                assert.equal(worker.spaceRooms.open(code), 1);
                await once(worker.ws, 'open');
                return worker;
            }
            const host = await pilot(null);
            const h = host.spaceRooms;
            assert.match(String(h.status()), /^[0-9]{8}$/);
            const guest = await pilot(String(h.status()));
            const g = guest.spaceRooms;
            const hello = Uint8Array.of(83,66,72,2,1,0,0,0);
            assert.equal(g.send(0,hello), 1);
            await once(host.ws,'message');
            const id = h.accept();
            assert.ok(id > 0);
            const dst = new Uint8Array(8);
            assert.equal(h.read(id,dst), 1);
            assert.deepEqual(dst,hello);
            const frame = new Uint8Array(7996);
            frame.set([83,66,70,2,1]);
            assert.equal(h.send(id,frame), 1);
            await once(guest.ws,'message');
            const snapshot = new Uint8Array(frame.length);
            assert.equal(g.read(0,snapshot), 1);
            assert.deepEqual(snapshot,frame);
            g.close(0);
            await once(host.ws,'message');
            assert.equal(h.read(id,dst), -1);
            h.close(0);
        """, "http://%s:%d" % self.server.server_address], cwd=Path(__file__).parent, timeout=8)
        if run.returncode == 77:
            self.skipTest("Node 22+ required")
        run.check_returncode()


if __name__ == "__main__":
    unittest.main()
