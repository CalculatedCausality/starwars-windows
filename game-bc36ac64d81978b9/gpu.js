// Classic worker script. See gpu.h for the two streams written by draw.c.
async function createTPMGPU(canvas) {
    if (!navigator.gpu) throw new Error("WebGPU requires a supported browser and secure context");
    const adapter = await navigator.gpu.requestAdapter({powerPreference: "high-performance"})
        || await navigator.gpu.requestAdapter({forceFallbackAdapter: true});
    if (!adapter) throw new Error("No WebGPU adapter available");
    const {vendor, architecture, device: model, description, isFallbackAdapter} = adapter.info || {};
    const info = {vendor, architecture, device: model, description, isFallbackAdapter};
    const device = await adapter.requestDevice();
    const {queue} = device;
    device.lost.then(({reason,message}) => {
        if (reason !== "destroyed" && !self.tpmMap) console.error("WebGPU device lost:", message);
    });
    const context = canvas.getContext("webgpu");
    const format = "rgba8unorm", depthFormat = "depth24plus-stencil8";
    const U = GPUTextureUsage;
    context.configure({device, format, alphaMode: "opaque", usage: U.RENDER_ATTACHMENT | U.COPY_DST});
    const {width, height} = canvas;
    const color = device.createTexture({size: [width, height], format,
        usage: U.RENDER_ATTACHMENT | U.COPY_SRC | U.TEXTURE_BINDING});
    const colorView = color.createView();
    const depthView = device.createTexture({size: [width, height], format: depthFormat,
        usage: U.RENDER_ATTACHMENT}).createView();

    // A single storage binding holds the per-draw constants. Two-float
    // alignment preserves C's 280-byte stride even for odd-numbered draws.
    const module = device.createShaderModule({code: `
        struct Draw {
            header: array<u32, 4>, textureId: u32, replace: u32, state: array<u32, 14>,
            viewport: array<vec2i, 2>, scissor: array<vec2i, 2>,
            projection: array<vec2f, 8>, view: array<vec2f, 8>,
            fogRG: vec2f, fogBA: vec2f, start: f32, end: f32,
            alpha: f32, point: f32, bias: vec2f
        }
        @group(0) @binding(0) var<storage, read> draws: array<Draw>;
        @group(1) @binding(0) var image: texture_2d<f32>;
        @group(1) @binding(1) var filtering: sampler;

        struct Vertex {
            @location(0) position: vec3f,
            @location(1) uvq: vec3f,
            @location(2) color: vec4f
        }
        // Keep storage reads in the vertex stage. Fog and alpha are
        // constant across each primitive, including clipped triangles.
        struct Pixel {
            @builtin(position) position: vec4f,
            @location(0) uvq: vec3f,
            @location(1) color: vec4f,
            @location(2) distanceZ: f32,
            @location(3) @interpolate(flat) fog: vec3f,
            @location(4) @interpolate(flat) limits: vec3f
        }
        fn matrix(m: array<vec2f, 8>) -> mat4x4f {
            return mat4x4f(vec4f(m[0],m[1]),vec4f(m[2],m[3]),
                           vec4f(m[4],m[5]),vec4f(m[6],m[7]));
        }
        fn transform(v: Vertex, id: u32) -> Pixel {
            let eye = matrix(draws[id].view) * vec4f(v.position, 1);
            let p = matrix(draws[id].projection) * eye;
            let textured = draws[id].textureId != 0u;
            let color = select(v.color, vec4f(1), textured && draws[id].replace == 1u);
            let uvq = select(vec3f(0,0,1), v.uvq, textured);
            let fog = vec3f(draws[id].fogRG, draws[id].fogBA.x);
            let limits = vec3f(draws[id].start, draws[id].end, draws[id].alpha);
            return Pixel(vec4f(p.xy, (p.z+p.w)*0.5, p.w), uvq, color, abs(eye.z), fog, limits);
        }
        @vertex fn vertex(v: Vertex, @builtin(instance_index) id: u32) -> Pixel {
            return transform(v,id);
        }
        // WebGPU points are fixed at one pixel. Instance a square per star.
        @vertex fn point(v: Vertex, @builtin(vertex_index) index: u32) -> Pixel {
            let id = index / 6u;
            var pixel = transform(v,id);
            let corners = array<vec2f,6>(vec2f(-1,-1),vec2f(1,-1),vec2f(-1,1),
                                          vec2f(-1,1),vec2f(1,-1),vec2f(1,1));
            let delta = corners[index % 6u] * draws[id].point / vec2f(draws[id].viewport[1]);
            pixel.position += vec4f(delta * pixel.position.w, 0, 0);
            return pixel;
        }
        @fragment fn shade(p: Pixel) -> @location(0) vec4f {
            let c = textureSample(image, filtering, p.uvq.xy / p.uvq.z) * p.color;
            if (c.a <= p.limits.z) { discard; }
            let start = p.limits.x;
            let end = p.limits.y;
            if (start == end) { return c; }
            return vec4f(mix(c.rgb, p.fog, saturate((p.distanceZ-start)/(end-start))), c.a);
        }

        struct Screen {
            @builtin(position) position: vec4f,
            @location(0) @interpolate(flat) id: u32
        }
        @vertex fn screen(@builtin(vertex_index) i: u32, @builtin(instance_index) id: u32) -> Screen {
            return Screen(vec4f(select(-1.,3.,i==1u), select(-1.,3.,i==2u), 1, 1), id);
        }
        @fragment fn clearRect(p: Screen) -> @location(0) vec4f {
            return vec4f(draws[p.id].fogRG, draws[p.id].fogBA);
        }
        @fragment fn capture(p: Screen) -> @location(0) vec4f {
            let xy = vec2i(p.position.xy) - draws[p.id].scissor[0] + draws[p.id].viewport[0];
            let source = vec2i(xy.x, i32(textureDimensions(image).y)-1-xy.y);
            return vec4f(textureLoad(image,source,0).rgb, 1);
        }
    `});
    const errors = (await module.getCompilationInfo()).messages.filter(m => m.type === "error");
    if (errors.length) throw new Error(errors.map(m => `${m.lineNum}: ${m.message}`).join("\n"));

    const fragment = GPUShaderStage.FRAGMENT;
    const drawLayout = device.createBindGroupLayout({entries: [
        {binding: 0, visibility: GPUShaderStage.VERTEX | fragment, buffer: {type: "read-only-storage"}}
    ]});
    const textureLayout = device.createBindGroupLayout({entries: [
        {binding: 0, visibility: fragment, texture: {}},
        {binding: 1, visibility: fragment, sampler: {}}
    ]});
    const layout = device.createPipelineLayout({bindGroupLayouts: [drawLayout, textureLayout]});
    const clearLayout = device.createPipelineLayout({bindGroupLayouts: [drawLayout]});
    function textureGroup(view, sampler) {
        return device.createBindGroup({layout: textureLayout, entries: [
            {binding: 0, resource: view}, {binding: 1, resource: sampler}
        ]});
    }
    const captureGroup = textureGroup(colorView, device.createSampler());
    const capturePipeline = device.createRenderPipeline({
        layout, vertex: {module, entryPoint: "screen"},
        fragment: {module, entryPoint: "capture", targets: [{format}]}
    });

    const textures = new Map(), samplers = new Map();
    function remove(id) {
        textures.get(id)?.texture.destroy();
        textures.delete(id);
    }
    function upload(heap, id, level, w, h, ptr) {
        let entry = textures.get(id);
        if (!level && (!entry || entry.texture.width !== w || entry.texture.height !== h || !ptr)) {
            remove(id);
            const texture = device.createTexture({format, size: [w,h],
                mipLevelCount: ptr ? 1 + Math.floor(Math.log2(Math.max(w,h))) : 1,
                usage: U.TEXTURE_BINDING | U.COPY_DST | U.RENDER_ATTACHMENT});
            entry = {texture, levels: 0};
            textures.set(id, entry);
        }
        if (ptr) queue.writeTexture({texture: entry.texture, mipLevel: level},
            heap.subarray(ptr, ptr + 4*w*h), {bytesPerRow: w*4}, [w,h]);
        // Some native textures provide a partial chain. Expose only uploaded levels.
        if (entry.levels !== level + 1) {
            entry.levels = level + 1;
            entry.last = null;
        }
    }
    upload(new Uint8Array([0,0,0,0,255,255,255,255]), 0, 0, 1, 1, 4);
    const address = mode => mode === 0x2901 ? "repeat" : mode === 0x8370 ? "mirror-repeat" : "clamp-to-edge";
    function binding(id, filter, wrap) {
        const entry = textures.get(id) || textures.get(0);
        if (entry.last && entry.filter === filter && entry.wrap === wrap) return entry.last;
        const key = `${filter}:${wrap}`;
        const min = filter & 65535;
        let sampler = samplers.get(key);
        if (!sampler) {
            sampler = device.createSampler({
                minFilter: min & 1 ? "linear" : "nearest",
                magFilter: filter >>> 16 === 0x2601 ? "linear" : "nearest",
                mipmapFilter: min >= 0x2702 ? "linear" : "nearest",
                addressModeU: address(wrap & 65535), addressModeV: address(wrap >>> 16)
            });
            samplers.set(key, sampler);
        }
        // A base-only view keeps min and mag filters independent.
        const mipLevelCount = min >= 0x2700 ? entry.levels : 1;
        entry.filter = filter;
        entry.wrap = wrap;
        entry.last = textureGroup(entry.texture.createView({mipLevelCount}), sampler);
        return entry.last;
    }

    const compare = ["never","less","equal","less-equal","greater","not-equal","greater-equal","always"];
    const factors = ["src","one-minus-src","src-alpha","one-minus-src-alpha",
        "dst-alpha","one-minus-dst-alpha","dst","one-minus-dst","src-alpha-saturated"];
    const factor = n => n === 0 ? "zero" : n === 1 ? "one" : factors[n - 0x300];
    const ops = {0: "zero", 0x1e00: "keep", 0x1e01: "replace", 0x1e02: "increment-clamp",
        0x1e03: "decrement-clamp", 0x150a: "invert"};
    const pipelines = new Map();
    function pipeline(d, f, i) {
        const primitive = d[i+3], depth = d[i+8], stencil = d[i+16], equation = d[i+14];
        const key = [primitive, depth, d[i+9], d[i+10], d[i+11], d[i+12], d[i+13],
            equation, d[i+15], stencil, d[i+18], d[i+19], d[i+68], d[i+69]].join(",");
        let pipe = pipelines.get(key);
        if (pipe) return pipe;
        const target = {format, writeMask: d[i+15]};
        if (equation) {
            const component = {srcFactor: factor(d[i+12]), dstFactor: factor(d[i+13]),
                operation: equation === 0x800b ? "reverse-subtract" : equation === 0x800a ? "subtract" : "add"};
            target.blend = {color: component, alpha: component};
        }
        const face = stencil ? {compare: compare[stencil-0x200], passOp: ops[d[i+19]]} : {};
        const triangles = primitive === 4;
        pipe = device.createRenderPipeline({
            layout,
            vertex: {module, entryPoint: primitive ? "vertex" : "point", buffers: [{
                arrayStride: 28, stepMode: primitive ? "vertex" : "instance",
                attributes: [
                    {shaderLocation: 0, offset: 0, format: "float32x3"},
                    {shaderLocation: 1, offset: 12, format: "float32x3"},
                    {shaderLocation: 2, offset: 24, format: "unorm8x4"}
                ]
            }]},
            fragment: {module, entryPoint: "shade", targets: [target]},
            primitive: {topology: primitive === 1 ? "line-list" : "triangle-list",
                frontFace: d[i+11] === 0x900 ? "cw" : "ccw",
                cullMode: !triangles || !d[i+10] ? "none" : d[i+10] === 0x404 ? "front" : "back"},
            depthStencil: {format: depthFormat, depthWriteEnabled: !!(depth && d[i+9]),
                depthCompare: depth ? compare[depth-0x200] : "always",
                depthBias: triangles ? Math.round(f[i+69]) : 0,
                depthBiasSlopeScale: triangles ? f[i+68] : 0,
                stencilFront: face, stencilBack: face, stencilReadMask: d[i+18] & 255}
        });
        pipelines.set(key, pipe);
        return pipe;
    }

    function clearPipeline(bits) {
        let pipe = pipelines.get(bits);
        if (!pipe) {
            const face = {passOp: bits & 4 ? "zero" : "keep"};
            pipe = device.createRenderPipeline({
                layout: clearLayout, vertex: {module, entryPoint: "screen"},
                fragment: {module, entryPoint: "clearRect", targets: [{format, writeMask: bits & 1 ? 15 : 0}]},
                depthStencil: {format: depthFormat, depthWriteEnabled: !!(bits & 2),
                    depthCompare: "always", stencilFront: face, stencilBack: face}
            });
            pipelines.set(bits, pipe);
        }
        return pipe;
    }
    function grow(buffer, bytes, usage) {
        if (buffer && buffer.size >= bytes) return buffer;
        buffer?.destroy();
        return device.createBuffer({size: 2 ** Math.ceil(Math.log2(Math.max(4096,bytes))),
            usage: usage | GPUBufferUsage.COPY_DST});
    }
    let vertices, constants, drawGroup, geometry;
    function storeGeometry(heap,ptr,first,count,limit) {
        geometry ??= device.createBuffer({size:limit*28,usage:GPUBufferUsage.VERTEX|GPUBufferUsage.COPY_DST});
        queue.writeBuffer(geometry,first*28,heap,ptr,count*28);
    }
    function submit(heap, vp, vertexCount, dp, drawCount) {
        if (!drawCount) return;
        const bytes = drawCount * 280;
        vertices = grow(vertices, vertexCount * 28, GPUBufferUsage.VERTEX);
        const next = grow(constants, bytes, GPUBufferUsage.STORAGE);
        if (next !== constants) {
            constants = next;
            drawGroup = device.createBindGroup({layout: drawLayout,
                entries: [{binding: 0, resource: {buffer: constants}}]});
        }
        if (vertexCount) queue.writeBuffer(vertices, 0, heap, vp, vertexCount*28);
        queue.writeBuffer(constants, 0, heap, dp, bytes);
        const d = new Uint32Array(heap.buffer, heap.byteOffset + dp, drawCount*70);
        const s = new Int32Array(d.buffer, d.byteOffset, d.length);
        const f = new Float32Array(d.buffer, d.byteOffset, d.length);
        const encoder = device.createCommandEncoder();
        let pass, lastPipe, lastGroup, prev, resident;
        function begin(bits, i) {
            pass = encoder.beginRenderPass({
                colorAttachments: [{view: colorView, loadOp: bits & 1 ? "clear" : "load", storeOp: "store",
                    clearValue: bits & 1 ? f.subarray(i+60,i+64) : undefined}],
                depthStencilAttachment: {view: depthView, depthLoadOp: bits & 2 ? "clear" : "load",
                    depthStoreOp: "store", depthClearValue: 1, stencilLoadOp: bits & 4 ? "clear" : "load",
                    stencilStoreOp: "store", stencilClearValue: 0}
            });
            pass.setBindGroup(0, drawGroup);
            pass.setVertexBuffer(0, vertices);
            resident=false;
            lastPipe = lastGroup = null;
            prev = -1;
        }
        for (let id=0, i=0; id<drawCount; id++, i+=70) {
            const op = d[i], count = d[i+2], tex = d[i+4];
            const x = s[i+20], y = s[i+21], w = s[i+22], h = s[i+23];
            const sx = s[i+24], sy = s[i+25], sw = s[i+26], sh = s[i+27];
            if (op === 2) {
                pass?.end();
                pass = null;
                const target = textures.get(tex);
                target.capture ??= target.texture.createView({mipLevelCount: 1});
                const copy = encoder.beginRenderPass({colorAttachments: [
                    {view: target.capture, loadOp: "load", storeOp: "store"}]});
                copy.setPipeline(capturePipeline);
                copy.setBindGroup(0, drawGroup);
                copy.setBindGroup(1, captureGroup);
                copy.setScissorRect(sx,sy,w,h);
                copy.draw(3,1,0,id);
                copy.end();
                continue;
            }
            const left = sw < 0 ? 0 : Math.max(0,sx), top = sw < 0 ? 0 : Math.max(0,height-sy-sh);
            const right = sw < 0 ? width : Math.min(width,sx+sw);
            const bottom = sw < 0 ? height : Math.min(height,height-sy);
            if (!count || right <= left || bottom <= top) continue;
            if (op === 1 && right-left === width && bottom-top === height) {
                pass?.end();
                begin(count,i);
                continue;
            }
            if (!pass) begin(0,i);
            if (prev < 0 || sx !== s[prev+24] || sy !== s[prev+25] || sw !== s[prev+26] || sh !== s[prev+27])
                pass.setScissorRect(left,top,right-left,bottom-top);
            if (op === 1) {
                pass.setViewport(0,0,width,height,0,1);
                pass.setPipeline(clearPipeline(count));
                pass.draw(3,1,0,id);
                prev = -1;
                lastPipe = lastGroup = null;
                continue;
            }
            if (prev < 0 || x !== s[prev+20] || y !== s[prev+21] || w !== s[prev+22] || h !== s[prev+23])
                pass.setViewport(x,height-y-h,w,h,0,1);
            if (prev < 0 || d[i+17] !== d[prev+17]) pass.setStencilReference(d[i+17] & 255);
            let same = prev >= 0 && d[i+3] === d[prev+3] && d[i+68] === d[prev+68] && d[i+69] === d[prev+69];
            for (let j=8; same && j<20; j++) same = d[i+j] === d[prev+j];
            if (!same) {
                const pipe = pipeline(d,f,i);
                if (lastPipe !== pipe) pass.setPipeline(pipe);
                lastPipe = pipe;
            }
            const group = binding(tex,d[i+6],d[i+7]);
            if (lastGroup !== group) pass.setBindGroup(1,group);
            lastGroup = group;
            const fixed=!!(d[i+1]&0x80000000);
            if(fixed!==resident){
                pass.setVertexBuffer(0,fixed?geometry:vertices);
                resident=fixed;
            }
            if (d[i+3]) pass.draw(count,1,d[i+1]&0x7fffffff,id);
            else pass.draw(6,count,id*6,d[i+1]);
            prev = i;
        }
        pass?.end();
        queue.submit([encoder.finish()]);
    }
    function present() {
        const encoder = device.createCommandEncoder();
        encoder.copyTextureToTexture({texture: color}, {texture: context.getCurrentTexture()}, [width,height]);
        queue.submit([encoder.finish()]);
    }
    // Retain the owning instance and adapter as well as the device while
    // the worker waits behind the editor or another level.
    return {gpu: navigator.gpu, adapter, info, upload, remove, submit, present,
        submitted:()=>queue.onSubmittedWorkDone(),lost:device.lost,storeGeometry,
        dispose() { context.unconfigure(); device.destroy(); }};
}
