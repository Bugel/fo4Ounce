#!/usr/bin/env python3
"""dxvk.py switch|x64|arm: write out/dxvk_<target>/build.ninja for DXVK's native D3D11 + DXGI (dxvk/, version 3.2.1 with the port's changes) as one static
library, libf4d3d11.a. The file lists come from DXVK's own meson files. 'shaders' makes the headers of its built-in shaders (needs glslc, once, on the PC).
  switch: run ninja in the toolchain container (tools/dxvk.sh); x64: this PC, for tests on its own graphics card; arm: arm64 Linux (qemu)"""
import re, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent; D = HERE / 'dxvk'; GEN = D / 'gen'
def meson(name, var): t = (D / 'meson' / (name + '.meson')).read_text(); m = re.search(r'^%s = (?:files\()?\[(.*?)\]' % var, t, re.S | re.M); return re.findall(r"'([^']+)'", m[1])
def shaders():
    GEN.mkdir(exist_ok=True)
    for s in ['src/dxvk/' + x for x in meson('dxvk', 'dxvk_shaders')] + ['src/d3d11/' + x for x in meson('d3d11', 'd3d11_shaders')]:
        n = Path(s).stem; stage = Path(s).suffix[1:]
        c = subprocess.run(['glslc', '--target-env=vulkan1.3', '-fshader-stage=' + stage, '-mfmt=num', '-o', '-', str(D / s)], capture_output=True, text=True, check=True).stdout
        (GEN / (n + '.h')).write_text('#pragma once\nconst uint32_t %s[] = {\n%s};\n' % (n, c.replace(',\n', ',\n') + '\n'))
    (GEN / 'version.h').write_text('#pragma once\n#define DXVK_VERSION "v3.2.1-f4"\n'); (GEN / 'buildenv.h').write_text('#pragma once\n#define DXVK_TARGET "f4"\n#define DXVK_COMPILER "gcc"\n#define DXVK_COMPILER_VERSION __VERSION__\n')
def sources():
    s = ['src/util/' + x for x in meson('util', 'util_src')] + ['src/spirv/spirv_code_buffer.cpp', 'src/vulkan/vulkan_loader.cpp', 'src/vulkan/vulkan_names.cpp', 'src/wsi/wsi_edid.cpp', 'src/wsi/wsi_platform.cpp', 'src/wsi/f4/wsi_f4.cpp']
    s += ['src/dxvk/' + x for x in meson('dxvk', 'dxvk_src')] + ['src/dxgi/' + x for x in meson('dxgi', 'dxgi_src')]
    s += [str(Path('src/d3d11') / x).replace('src/d3d11/../', 'src/') for v in ('d3d11_src', 'd3d10_src') for x in meson('d3d11', v)]
    s += ['subprojects/dxbc-spirv/' + x for v in ('sm5_files', 'spv_files', 'dxbc_spv_files') for x in meson('dxbc', v)]
    return s
INC = ['include/native', 'include/native/windows', 'include/native/directx', 'include/vulkan/include', 'include/spirv/include', 'subprojects/dxbc-spirv', 'gen', 'src/util']
def ninja(t):
    out = HERE / ('out/dxvk_' + t); out.mkdir(parents=True, exist_ok=True); up = '../../dxvk/'
    fl = '-O2 -DNDEBUG -w -DDXVK_WSI_F4 -DF4_LOG -DDXBC_SPV_ENABLE_SM5 -DDXBC_SPV_ENABLE_SPIRV -ffunction-sections -fdata-sections ' + ' '.join('-I' + up + i for i in INC)
    if t == 'switch':
        p = '/opt/devkitpro/devkitA64/bin/aarch64-none-elf-'; cc, cxx, ar = p + 'gcc', p + 'g++', p + 'gcc-ar'
        fl += ' $cpu -mtp=soft -fPIE -D__SWITCH__ -I/opt/devkitpro/libounce/include -I/opt/devkitpro/libnx/include'
    elif t == 'x64': cc, cxx, ar = 'gcc', 'g++', 'ar'; fl += ' -msse3 -fPIC -g1'
    else:
        R = str(HERE / 'host/root/usr'); cc = 'clang --target=aarch64-linux-gnu -isystem %s/aarch64-linux-gnu/include' % R; ar = 'llvm-ar-19'; fl += ' -fPIC'
        cxx = 'clang++ --target=aarch64-linux-gnu -nostdinc++ -isystem /usr/include/c++/14 -isystem /usr/include/x86_64-linux-gnu/c++/14 -isystem %s/aarch64-linux-gnu/include' % R
    b = ['cc = ' + cc, 'cxx = ' + cxx, 'ar = ' + ar, 'cpu = ' + ('-mcpu=cortex-a78c+crypto' if t == 'switch' else ''), 'flags = ' + fl,
         'rule cc\n command = $cc -MMD -MF $out.d $flags -c $in -o $out\n depfile = $out.d\n deps = gcc\n description = $in', 'rule cxx\n command = $cxx -std=gnu++17 -MMD -MF $out.d $flags -c $in -o $out\n depfile = $out.d\n deps = gcc\n description = $in',
         'rule ar\n command = rm -f $out && $ar rcs $out @$out.rsp\n rspfile = $out.rsp\n rspfile_content = $in\n description = $out']
    os_ = []
    for s in dict.fromkeys(sources()): o = 'obj/' + s.replace('/', '_').rsplit('.', 1)[0] + '.o'; os_.append(o); b.append('build %s: %s %s' % (o, 'cc' if s.endswith('.c') else 'cxx', up + s))
    b.append('build libf4d3d11.a: ar ' + ' '.join(os_)); b.append('default libf4d3d11.a'); (out / 'build.ninja').write_text('\n'.join(b) + '\n'); print(t, len(os_), 'files')
if __name__ == '__main__':
    for t in sys.argv[1:]: shaders() if t == 'shaders' else ninja(t)
