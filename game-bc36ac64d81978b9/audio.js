// One instance per game worker. The caller owns the shared AudioContext.
function createTPMAudio(context) {
    const devices = new Map();
    let closed = false;

    function complete(device, block) {
        device.queue.delete(block);
        device.port.postMessage(block.ticket);
    }

    function schedule(device, block) {
        const source = context.createBufferSource();
        source.buffer = block.buffer;
        source.connect(context.destination);
        block.source = source;
        source.onended = () => {
            if (block.source !== source) return;
            source.disconnect();
            complete(device, block);
        };
        // Use the sample timeline, never message arrival intervals. Leave a
        // rendering quantum or two of lead when starting after an underrun.
        const now = context.currentTime;
        block.start = device.end > now ? device.end : now + 256 / context.sampleRate;
        device.end = block.start + (block.buffer.duration - block.offset);
        source.start(block.start, block.offset);
    }

    function stop(block) {
        if (!block.source) return;
        block.source.onended = null;
        block.source.stop();
        block.source.disconnect();
        block.source = null;
    }

    function reset(device) {
        for (const block of device.queue) stop(block);
        // The worker returns all pending headers synchronously on reset.
        device.queue.clear();
        device.paused = false;
        device.end = 0;
    }

    function receive(data) {
        if (data.type !== 'audio') return;
        if (closed) {
            if (data.port) data.port.close();
            return;
        }
        const {id, op} = data;
        if (op === 'open') {
            devices.set(id, {port:data.port, queue:new Set(), paused:false, end:0});
            return;
        }
        const device = devices.get(id);
        if (!device) return;
        switch (op) {
        case 'write': {
            const {pcm, channels, rate, ticket} = data;
            const input = new Int16Array(pcm);
            const buffer = context.createBuffer(channels, input.length / channels, rate);
            for (let c = 0; c < channels; c++) {
                const output = buffer.getChannelData(c);
                for (let i = 0, j = c; i < output.length; i++, j += channels)
                    output[i] = input[j] / 32768;
            }
            const block = {ticket, buffer, offset:0, source:null};
            device.queue.add(block);
            if (!device.paused) schedule(device, block);
            break;
        }
        case 'pause': {
            if (device.paused) break;
            device.paused = true;
            const now = context.currentTime;
            device.end = 0;
            for (const block of device.queue) {
                block.offset += Math.max(0, now - block.start);
                stop(block);
                if (block.offset >= block.buffer.duration) complete(device, block);
            }
            break;
        }
        case 'restart':
            if (!device.paused) break;
            device.paused = false;
            for (const block of device.queue) schedule(device, block);
            break;
        case 'reset':
            reset(device);
            break;
        case 'close':
            reset(device);
            device.port.close();
            devices.delete(id);
            break;
        }
    }

    function close() {
        closed = true;
        for (const device of devices.values()) {
            reset(device);
            device.port.close();
        }
        devices.clear();
    }
    return {receive, close};
}
