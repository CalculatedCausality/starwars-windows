// One connection per dedicated game worker. Guests send ordinary wire.h
// records. On the host link only, a little-endian channel precedes each
// record; a channel without a record closes that guest in either direction.
self.spaceRooms = (() => {
    let socket, room, host, channels, started;

    function close(id) {
        if (!id) {
            if (socket) socket.close();
            socket = null;
            channels = null;
        } else if (channels && channels.has(id)) {
            if (send(id, new Uint8Array(0)) !== 1) close(0);
            else channels.delete(id);
        }
    }

    function open(code) {
        close(0);
        host = code === null;
        let ws;
        try {
            room = host ? 10000000 + crypto.getRandomValues(new Uint32Array(1))[0] % 90000000 : 0;
            const protocol = host ? 'host.' + room : 'join.' + code;
            const url = new URL('/rooms', self.location.origin);
            if (url.protocol !== 'https:' && url.protocol !== 'http:') return 0;
            url.protocol = url.protocol === 'https:' ? 'wss:' : 'ws:';
            ws = new WebSocket(url, protocol);
        } catch {
            return 0;
        }
        socket = ws;
        started = performance.now();
        channels = new Map();
        if (!host) channels.set(0, {queue: []});
        ws.binaryType = 'arraybuffer';
        ws.onmessage = ({data}) => {
            if (socket !== ws) return;
            if (!(data instanceof ArrayBuffer) || data.byteLength > 8192) return close(0);
            let id = 0, record = new Uint8Array(data);
            if (host) {
                if (record.length !== 4 && record.length !== 12) return close(0);
                id = new DataView(data).getInt32(0, true);
                if (id <= 0) return close(0);
                record = record.subarray(4);
                if (!record.length) {
                    channels.delete(id);
                    return;
                }
                if (record[2] === 72) { // SL_HELLO
                    if (channels.size >= 7 || channels.has(id)) return close(0);
                    channels.set(id, {pending: true, queue: []});
                }
            }
            const channel = channels.get(id);
            if (!channel) return; // Already dropped while input was in flight.
            if (channel.queue.length >= (host ? 32 : 8)) {
                if (host) return close(id);
                channel.queue.shift(); // Guest snapshots are self-contained.
            }
            channel.queue.push(record);
        };
        ws.onerror = () => { if (socket === ws) close(0); };
        return 1;
    }

    function status() {
        if (!socket || socket.readyState >= WebSocket.CLOSING) return -1;
        if (socket.readyState === WebSocket.CONNECTING)
            return performance.now() - started < 8000 ? 0 : -1;
        return host ? room : 1;
    }

    function accept() {
        for (const [id, channel] of channels) {
            if (channel.pending) {
                channel.pending = false;
                return id;
            }
        }
        return 0;
    }

    function read(id, dst) {
        if (status() < 0 || !channels.has(id)) return -1;
        const record = channels.get(id).queue.shift();
        if (!record) return 0;
        if (record.length !== dst.length) return -1;
        dst.set(record);
        return 1;
    }

    function send(id, record) {
        const state = status();
        if (state < 0 || !channels.has(id)) return -1;
        if (!state || socket.bufferedAmount > (host ? 131072 : 256)) return 0;
        // Copy out of the Wasm heap (also works with shared memory).
        const packet = new Uint8Array(record.length + (id ? 4 : 0));
        if (id) new DataView(packet.buffer).setInt32(0, id, true);
        packet.set(record, id ? 4 : 0);
        socket.send(packet);
        return 1;
    }

    return {open, close, status, accept, read, send};
})();
