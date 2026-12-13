# CeimGS — Third-party notices and pending review

Private v1.0 staging record. This document preserves identified third-party attribution; it is not a new CeimGS licence, a complete binary notice bundle, or permission to distribute the reconstructed engine.

## MAME ES5503 hardware-response model

Source: `ceimgs/doc_volume.c`, existing BSD-3-Clause. Hardware-response fit derived from MAME ES5503 v3.1; reference blob d66ceb13e8409c72836487e983162908430763fc, [upstream](https://github.com/mamedev/mame/blob/master/src/devices/sound/es5503.cpp). Preserve source header and reproduce copyright, conditions and disclaimer in binary materials. No endorsement. This is the identified adaptation, not a blanket licence for all MAME or the CeimGS audio implementation.

```text
Copyright (c) R. Belmont
Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:
1. Redistributions of source code must retain the above copyright notice,
   this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.
3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.
THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
```

## Hash Function Prospector — lowbias32

Chris Wellons; `tactical_mix()` in `ceimgs/enhanced/winged_man.c` matches the published lowbias32 operation sequence and constants. [Project](https://github.com/skeeto/hash-prospector), [article](https://nullprogram.com/blog/2018/07/31/); upstream UNLICENSE blob 68a49daad8ff7e35068f2b7a97d643aab440eaec. Acknowledge algorithm provenance, do not claim invention; retain the following upstream terms. Review actual incorporation and relevant jurisdiction before activation.

```text
This is free and unencumbered software released into the public domain.

Anyone is free to copy, modify, publish, use, compile, sell, or
distribute this software, either in source code form or as a compiled
binary, for any purpose, commercial or non-commercial, and by any
means.

In jurisdictions that recognize copyright laws, the author or authors
of this software dedicate any and all copyright interest in the
software to the public domain. We make this dedication for the benefit
of the public at large and to the detriment of our heirs and
successors. We intend this dedication to be an overt act of
relinquishment in perpetuity of all present and future rights to this
software under copyright law.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.

For more information, please refer to <http://unlicense.org/>
```

## Technical references and packaged runtime

KEGS sound.c (Kent Dickey) was consulted as a technical reference; copied expression or linkage has not been established. Further expression review is required. Apple IIgs, Ensoniq and ProDOS technical documentation informed the reconstruction; no redistribution of those documents is claimed.

Actual packaged dependencies and notices remain to be verified: the native MSVC Release runtime and Windows dependencies; CPython, Tcl/Tk, PyInstaller bootloader and all collected modules, DLLs and data for the Asset Manager. Capture exact versions and applicable full licence texts before any corresponding distribution. Branding artwork rights and original game rights remain separate unresolved gates. Original game media are not supplied.

See [LEGAL.md](LEGAL.md). No combined source or binary distribution has been cleared.
