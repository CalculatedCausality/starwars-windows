// Classic script for both window and worker. Packet offsets are words (gpu.h).
function createTPMWebGL(canvas) {
    // The editor samples the last presented canvas after the compositor runs.
    const options = {alpha:false, antialias:false, depth:false, stencil:false, preserveDrawingBuffer:true};
    const gl2 = canvas.getContext("webgl2",options);
    const gl = gl2 || canvas.getContext("webgl",options);
    if (!gl) throw new Error("This browser could not create a WebGL 2 or WebGL 1 context");
    const info = {backend: gl2 ? "WebGL 2" : "WebGL 1",
        vendor: gl.getParameter(gl.VENDOR), description: gl.getParameter(gl.RENDERER)};
    const {width,height} = canvas;
    const T = gl.TEXTURE_2D, F = gl.FRAMEBUFFER, B = gl.ARRAY_BUFFER;
    const limit = gl.getParameter(gl.MAX_TEXTURE_SIZE);
    if (Math.max(width,height) > Math.min(limit,gl.getParameter(gl.MAX_RENDERBUFFER_SIZE)))
        throw new Error(`${info.backend} cannot render a ${width}×${height} game frame`);

    // GLSL ES 1.00 works on both APIs. Older phones may only support mediump
    // in fragments; keep the varying declarations identical in both stages.
    const precision = gl.getShaderPrecisionFormat(gl.FRAGMENT_SHADER,gl.HIGH_FLOAT)?.precision
        ? "highp" : "mediump";
    function program(vertex,fragment) {
        const p = gl.createProgram();
        function attach(type,source) {
            const shader = gl.createShader(type);
            gl.shaderSource(shader,source);
            gl.compileShader(shader);
            if (!gl.getShaderParameter(shader,gl.COMPILE_STATUS))
                throw new Error(`${info.backend} shader: ${gl.getShaderInfoLog(shader)}`);
            gl.attachShader(p,shader);
            gl.deleteShader(shader);
        }
        attach(gl.VERTEX_SHADER,vertex);
        attach(gl.FRAGMENT_SHADER,`precision ${precision} float;\n` + fragment);
        gl.bindAttribLocation(p,0,"position");
        gl.bindAttribLocation(p,1,"uvq");
        gl.bindAttribLocation(p,2,"color");
        gl.linkProgram(p);
        if (!gl.getProgramParameter(p,gl.LINK_STATUS))
            throw new Error(`${info.backend} program: ${gl.getProgramInfoLog(p)}`);
        return p;
    }
    const varyings = `
        varying ${precision} vec3 coord;
        varying lowp vec4 tint;
        varying ${precision} float distanceZ;
    `;
    const draw = program(varyings + `
        attribute vec3 position, uvq;
        attribute vec4 color;
        uniform mat4 projection, view;
        uniform float size;
        uniform int mode;
        void main() {
            vec4 eye = view * vec4(position,1.);
            gl_Position = projection * eye;
            gl_PointSize = size;
            distanceZ = abs(eye.z);
            coord = mode == 0 ? vec3(0.,0.,1.) : uvq;
            tint = mode == 2 ? vec4(1.) : color;
        }`, varyings + `
        uniform sampler2D image;
        uniform vec3 fog, limits;
        void main() {
            vec4 c = texture2DProj(image,coord) * tint;
            if (c.a <= limits.z) discard;
            if (limits.x != limits.y)
                c.rgb = mix(c.rgb,fog,clamp((distanceZ-limits.x)/(limits.y-limits.x),0.,1.));
            gl_FragColor = c;
        }`);
    const u = {};
    for (const name of ["projection","view","size","mode","fog","limits"])
        u[name] = gl.getUniformLocation(draw,name);

    // Keep the game frame across submits, swaps and transferToImageBitmap.
    // Both presentation and framebuffer captures read it as opaque RGB.
    const screen = program(`
        attribute vec2 position;
        uniform vec4 source;
        varying ${precision} vec2 uv;
        void main() {
            gl_Position = vec4(position,0.,1.);
            uv = source.xy + (position+1.) * .5 * source.zw;
        }`, `
        varying ${precision} vec2 uv;
        uniform sampler2D image;
        void main() { gl_FragColor = vec4(texture2D(image,uv).rgb,1.); }`);
    const source = gl.getUniformLocation(screen,"source");
    const triangle = gl.createBuffer(), vertices = gl.createBuffer();
    gl.bindBuffer(B,triangle);
    gl.bufferData(B,new Float32Array([-1,-1,3,-1,-1,3]),gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.disable(gl.DITHER);
    const frame = gl.createFramebuffer(), capture = gl.createFramebuffer();
    const color = gl.createTexture(), depth = gl.createRenderbuffer();
    gl.bindFramebuffer(F,frame);
    gl.bindTexture(T,color);
    gl.texImage2D(T,0,gl.RGBA,width,height,0,gl.RGBA,gl.UNSIGNED_BYTE,null);
    gl.texParameteri(T,gl.TEXTURE_MIN_FILTER,gl.NEAREST);
    gl.texParameteri(T,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
    gl.texParameteri(T,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
    gl.texParameteri(T,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
    gl.framebufferTexture2D(F,gl.COLOR_ATTACHMENT0,T,color,0);
    gl.bindRenderbuffer(gl.RENDERBUFFER,depth);
    gl.renderbufferStorage(gl.RENDERBUFFER,gl2 ? gl.DEPTH24_STENCIL8 : gl.DEPTH_STENCIL,width,height);
    gl.framebufferRenderbuffer(F,gl.DEPTH_STENCIL_ATTACHMENT,gl.RENDERBUFFER,depth);
    if (gl.checkFramebufferStatus(F) !== gl.FRAMEBUFFER_COMPLETE)
        throw new Error(`${info.backend} requires a working color, depth and stencil framebuffer`);

    let bound = color;
    function bind(texture) {
        if (bound !== texture) gl.bindTexture(T,bound = texture);
    }
    const textures = new Map();
    function remove(id) {
        const entry = textures.get(id);
        if (!entry) return;
        gl.deleteTexture(entry.texture);
        if (bound === entry.texture) bound = null;
        textures.delete(id);
    }
    function upload(heap,id,level,w,h,ptr) {
        if (w > limit || h > limit) throw new Error(`${info.backend} texture exceeds ${limit}px`);
        let entry = textures.get(id);
        if (!level && (!entry || w !== entry.w || h !== entry.h)) {
            remove(id);
            entry = {texture:gl.createTexture(), w,h, restricted:!gl2 && ((w & (w-1)) || (h & (h-1)))};
            textures.set(id,entry);
        }
        if (level && entry.restricted) return;
        bind(entry.texture);
        // WebGL 1 requires a complete chain. Seed the missing tail before
        // replacing individual levels with the game's own mip images.
        if (!gl2 && level === 1) gl.generateMipmap(T);
        gl.texImage2D(T,level,gl.RGBA,w,h,0,gl.RGBA,gl.UNSIGNED_BYTE,
            ptr ? heap.subarray(ptr,ptr+4*w*h) : null);
        if (gl2) gl.texParameteri(T,gl.TEXTURE_MAX_LEVEL,level);
        entry.level = level;
        entry.filter = null;
    }
    upload(new Uint8Array([0,0,0,0,255,255,255,255]),0,0,1,1,4);
    function address(mode) {
        return mode === gl.REPEAT || mode === gl.MIRRORED_REPEAT ? mode : gl.CLAMP_TO_EDGE;
    }
    function sample(id,filter,wrap) {
        const entry = textures.get(id) || textures.get(0);
        bind(entry.texture);
        if (entry.filter !== filter) {
            let min = filter & 65535;
            if (!entry.level || min < gl.NEAREST_MIPMAP_NEAREST)
                min = min & 1 ? gl.LINEAR : gl.NEAREST;
            gl.texParameteri(T,gl.TEXTURE_MIN_FILTER,min);
            gl.texParameteri(T,gl.TEXTURE_MAG_FILTER,filter >>> 16 === gl.LINEAR ? gl.LINEAR : gl.NEAREST);
            entry.filter = filter;
        }
        if (entry.wrap !== wrap) {
            gl.texParameteri(T,gl.TEXTURE_WRAP_S,entry.restricted ? gl.CLAMP_TO_EDGE : address(wrap & 65535));
            gl.texParameteri(T,gl.TEXTURE_WRAP_T,entry.restricted ? gl.CLAMP_TO_EDGE : address(wrap >>> 16));
            entry.wrap = wrap;
        }
    }

    function blit(target,dx,dy,x,y,w,h) {
        gl.bindFramebuffer(F,target ? capture : null);
        if (target) gl.framebufferTexture2D(F,gl.COLOR_ATTACHMENT0,T,target,0);
        gl.disable(gl.SCISSOR_TEST);
        gl.disable(gl.DEPTH_TEST);
        gl.disable(gl.STENCIL_TEST);
        gl.disable(gl.CULL_FACE);
        gl.disable(gl.BLEND);
        gl.colorMask(true,true,true,true);
        gl.viewport(dx,dy,w,h);
        gl.useProgram(screen);
        gl.uniform4f(source,x/width,y/height,w/width,h/height);
        gl.bindBuffer(B,triangle);
        gl.vertexAttribPointer(0,2,gl.FLOAT,false,0,0);
        gl.disableVertexAttribArray(1);
        gl.disableVertexAttribArray(2);
        bind(color);
        gl.drawArrays(gl.TRIANGLES,0,3);
        if (target) gl.framebufferTexture2D(F,gl.COLOR_ATTACHMENT0,T,null,0);
    }
    function begin() {
        gl.bindFramebuffer(F,frame);
        gl.useProgram(draw);
        gl.bindBuffer(B,vertices);
        gl.enableVertexAttribArray(1);
        gl.enableVertexAttribArray(2);
        gl.vertexAttribPointer(0,3,gl.FLOAT,false,28,0);
        gl.vertexAttribPointer(1,3,gl.FLOAT,false,28,12);
        gl.vertexAttribPointer(2,4,gl.UNSIGNED_BYTE,true,28,24);
    }
    function toggle(cap,on) {
        if (on) gl.enable(cap);
        else gl.disable(cap);
    }
    let capacity = 0;
    function submit(heap,vp,vertexCount,dp,drawCount) {
        if (!drawCount) return;
        begin();
        const bytes = vertexCount*28;
        if (bytes > capacity) {
            capacity = 2 ** Math.ceil(Math.log2(Math.max(4096,bytes)));
            gl.bufferData(B,capacity,gl.STREAM_DRAW);
        }
        if (bytes) gl.bufferSubData(B,0,heap.subarray(vp,vp+bytes));
        const d = new Uint32Array(heap.buffer,heap.byteOffset+dp,drawCount*70);
        const s = new Int32Array(d.buffer,d.byteOffset,d.length);
        const f = new Float32Array(d.buffer,d.byteOffset,d.length);
        let prev = -1, i;
        function changed(start,n=1) {
            if (prev < 0) return true;
            for (let j=start; j<start+n; j++) if (d[i+j] !== d[prev+j]) return true;
            return false;
        }
        for (i=0; i<d.length; i+=70) {
            const op = d[i], count = d[i+2], tex = d[i+4];
            const x = s[i+20], y = s[i+21], w = s[i+22], h = s[i+23];
            if (op === 2) {
                blit(textures.get(tex).texture,s[i+24],s[i+25],x,y,w,h);
                begin();
                prev = -1;
                continue;
            }
            if (!count) continue;
            if (changed(24,4)) {
                const sw = s[i+26];
                toggle(gl.SCISSOR_TEST,sw >= 0);
                if (sw >= 0) gl.scissor(s[i+24],s[i+25],sw,s[i+27]);
            }
            if (op === 1) {
                gl.colorMask(true,true,true,true);
                gl.depthMask(true);
                gl.clearColor(f[i+60],f[i+61],f[i+62],f[i+63]);
                gl.clear((count&1 ? gl.COLOR_BUFFER_BIT : 0) | (count&2 ? gl.DEPTH_BUFFER_BIT : 0)
                    | (count&4 ? gl.STENCIL_BUFFER_BIT : 0));
                prev = -1;
                continue;
            }
            if (changed(20,4)) gl.viewport(x,y,w,h);
            if (changed(8)) {
                toggle(gl.DEPTH_TEST,d[i+8]);
                if (d[i+8]) gl.depthFunc(d[i+8]);
            }
            if (changed(9)) gl.depthMask(!!d[i+9]);
            if (changed(10,2)) {
                toggle(gl.CULL_FACE,d[i+10]);
                if (d[i+10]) gl.cullFace(d[i+10]);
                gl.frontFace(d[i+11] === gl.CW ? gl.CW : gl.CCW);
            }
            if (changed(12,3)) {
                toggle(gl.BLEND,d[i+14]);
                if (d[i+14]) {
                    gl.blendFunc(d[i+12],d[i+13]);
                    gl.blendEquation(d[i+14]);
                }
            }
            if (changed(15)) {
                const m = d[i+15];
                gl.colorMask(!!(m&1),!!(m&2),!!(m&4),!!(m&8));
            }
            if (changed(16,4)) {
                toggle(gl.STENCIL_TEST,d[i+16]);
                if (d[i+16]) {
                    gl.stencilFunc(d[i+16],d[i+17]&255,d[i+18]&255);
                    gl.stencilOp(gl.KEEP,gl.KEEP,d[i+19]);
                }
            }
            if (changed(68,2)) {
                const offset = f[i+68] || f[i+69];
                toggle(gl.POLYGON_OFFSET_FILL,offset);
                if (offset) gl.polygonOffset(f[i+68],f[i+69]);
            }
            if (changed(28,16)) gl.uniformMatrix4fv(u.projection,false,f.subarray(i+28,i+44));
            if (changed(44,16)) gl.uniformMatrix4fv(u.view,false,f.subarray(i+44,i+60));
            if (changed(60,3)) gl.uniform3f(u.fog,f[i+60],f[i+61],f[i+62]);
            if (changed(64,3)) gl.uniform3f(u.limits,f[i+64],f[i+65],f[i+66]);
            if (changed(67)) gl.uniform1f(u.size,f[i+67]);
            if (changed(4,2)) gl.uniform1i(u.mode,!tex ? 0 : d[i+5] === 1 ? 2 : 1);
            if (changed(4,4)) sample(tex,d[i+6],d[i+7]);
            gl.drawArrays(d[i+3],d[i+1],count);
            prev = i;
        }
    }
    function present() {
        blit(null,0,0,0,0,width,height);
    }
    function dispose() {
        for (const id of textures.keys()) remove(id);
        gl.useProgram(null);
        gl.deleteProgram(draw);
        gl.deleteProgram(screen);
        gl.deleteBuffer(vertices);
        gl.deleteBuffer(triangle);
        gl.deleteFramebuffer(frame);
        gl.deleteFramebuffer(capture);
        gl.deleteRenderbuffer(depth);
        gl.deleteTexture(color);
    }
    let loss;
    return {info,upload,remove,submit,present,dispose,
        get lost() {
            return loss ??= new Promise(resolve=>{
                gl.canvas.addEventListener("webglcontextlost",resolve,{once:true});
                if(gl.isContextLost())resolve();
            });
        }
    };
}
