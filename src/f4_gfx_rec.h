// The recording of what the game sends to Direct3D 11 (F4_GFX_RECORD, written by f4_gfx_null.c, played by test/gfx/replay.cpp).
// After the 8 bytes "F4GFXR1\n" records follow: u32 op, u32 number of words, u64 number of bytes, the words, the bytes. Objects are named by numbers from 1
// that are never used again; 0 is NULL. Floats are words with their bits. Descriptions are Direct3D's own structures.
#pragma once
enum {
    R_BUFFER = 1,   // id, bytes, usage, bind, cpu, misc, stride, has data | contents
    R_TEXTURE,      // id, dimensions 1..3, w, h, d, mips, layers, format, samples, usage, bind, cpu, misc, has data | every part, rows without gaps
    R_VIEW,         // id, kind (0 SRV, 1 UAV, 2 RTV, 3 DSV), resource | description
    R_SHADER,       // id, stage (VS HS DS GS PS CS) | DXBC
    R_LAYOUT,       // id, elements | elements {char name[32]; u32 index, format, slot, offset, class, step}, the shader with the signature
    R_STATE,        // id, kind (0 blend, 1 depth, 2 rasterizer, 3 sampler) | description
    R_DESTROY,      // id
    R_SET,          // what (0 constant buffers, 1 SRVs, 2 samplers, 3 compute UAVs), stage, first, n, ids
    R_SETSHADER,    // stage, id
    R_LAYOUT_SET,   // id
    R_VERTEX,       // first, n, {id, stride, offset}
    R_INDEX,        // id, format, offset
    R_TOPOLOGY,     // value
    R_TARGETS,      // n, 8 ids, depth id
    R_BLEND,        // id, 4 factors, mask
    R_DEPTH,        // id, reference
    R_RASTER,       // id
    R_VIEWPORTS,    // n | D3D11_VIEWPORT
    R_SCISSORS,     // n | D3D11_RECT
    R_DRAW,         // kind (0 Draw, 1 DrawIndexed, 2 DrawInstanced, 3 DrawIndexedInstanced), count, instances, first, base, first instance
    R_DISPATCH,     // x, y, z
    R_CLEAR_RT,     // id, 4 floats
    R_CLEAR_DS,     // id, flags, depth, stencil
    R_CLEAR_UAV,    // id, 1 for floats, 4 values
    R_MIPS,         // id
    R_RESOLVE,      // to, part, from, part, format
    R_COPY_REGION,  // to, part, x, y, z, from, part, has box, box
    R_COPY,         // to, from
    R_UPDATE,       // id, part, has box, box | rows without gaps
    R_WRITE,        // id, part, map type, offset, bytes | what changed in the mapped memory
    R_PRESENT,      // frame, id of the back buffer
    R_CLEARSTATE,
    R_START,        // frame: everything before is what was there when the recording began
};
