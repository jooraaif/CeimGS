/*
 CeimGS - DOC oscillator volume response

 Signed gain lookup for oscillator volume registers.
 Retains the MAME ES5503 attribution and licence below.
 See LEGAL.md for copyright and licensing information.
*/

/* Hardware-response fit derived from MAME ES5503 v3.1, R. Belmont.
 * Reference blob d66ceb13e8409c72836487e983162908430763fc.
 * https://github.com/mamedev/mame/blob/master/src/devices/sound/es5503.cpp
 * SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) R. Belmont
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * 3. Neither the name of the copyright holder nor the names of its
 *    contributors may be used to endorse or promote products derived from
 *    this software without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */
#include "doc_volume.h"

/* Precomputed signed Q8 response; no floating-point work in the renderer.
 * f(v) = (2.77 * log(1 + exp((v - 22.1)/2.77)))^1.104
 * gain(v) = round(65280 * (1.0042*f(v)/f(255) - 0.0042)), v > 0.
 * Register zero is explicitly silent; small negative gains model leakage.
 */
static const int32_t kDocVolumeQ8[256] =
{
    0, -274, -274, -274, -274, -274, -273, -273,
    -272, -272, -270, -268, -266, -261, -255, -246,
    -233, -215, -189, -152, -103, -38, 45, 147,
    269, 409, 567, 740, 925, 1120, 1324, 1534,
    1749, 1969, 2193, 2419, 2648, 2880, 3113, 3348,
    3585, 3823, 4063, 4304, 4547, 4790, 5035, 5280,
    5527, 5775, 6024, 6273, 6524, 6775, 7028, 7281,
    7535, 7789, 8045, 8301, 8558, 8816, 9074, 9333,
    9592, 9853, 10114, 10375, 10637, 10900, 11163, 11427,
    11692, 11957, 12222, 12488, 12755, 13022, 13290, 13558,
    13827, 14096, 14365, 14635, 14906, 15177, 15448, 15720,
    15992, 16265, 16538, 16812, 17086, 17360, 17635, 17910,
    18186, 18462, 18738, 19015, 19292, 19569, 19847, 20125,
    20404, 20683, 20962, 21242, 21522, 21802, 22083, 22364,
    22645, 22926, 23208, 23491, 23773, 24056, 24339, 24623,
    24907, 25191, 25475, 25760, 26045, 26330, 26616, 26902,
    27188, 27474, 27761, 28048, 28335, 28623, 28910, 29198,
    29487, 29775, 30064, 30353, 30643, 30932, 31222, 31512,
    31803, 32093, 32384, 32675, 32967, 33258, 33550, 33842,
    34135, 34427, 34720, 35013, 35306, 35600, 35893, 36187,
    36481, 36776, 37070, 37365, 37660, 37956, 38251, 38547,
    38843, 39139, 39435, 39731, 40028, 40325, 40622, 40920,
    41217, 41515, 41813, 42111, 42409, 42708, 43006, 43305,
    43605, 43904, 44203, 44503, 44803, 45103, 45403, 45704,
    46004, 46305, 46606, 46907, 47209, 47510, 47812, 48114,
    48416, 48718, 49020, 49323, 49626, 49929, 50232, 50535,
    50839, 51142, 51446, 51750, 52054, 52358, 52663, 52968,
    53272, 53577, 53882, 54188, 54493, 54799, 55105, 55410,
    55717, 56023, 56329, 56636, 56942, 57249, 57556, 57863,
    58171, 58478, 58786, 59094, 59402, 59710, 60018, 60326,
    60635, 60943, 61252, 61561, 61870, 62180, 62489, 62799,
    63108, 63418, 63728, 64038, 64348, 64659, 64969, 65280,
};

int32_t CeimGS_DocVolumeQ8(uint8_t volume)
{
    return kDocVolumeQ8[volume];
}
