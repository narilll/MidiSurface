#pragma once

#include <array>
#include <limits>

namespace ms::presentation {

// Ableton Live's Volume fader: the dB a 7-bit CC value 0..127 shows, with CC = v * 127 and v the
// device parameter value 0..1 (v >= 0.4 is linear, dB = (v - 0.85) * 40; below it the curve bends).
// Data: github.com/2slabs/gain-stage, references/live-fader-curve.tsv (MIT licence, measured
// in Live 12.4 beta), sampled at v = CC / 127; see docs/LICENSING.md. The CC -> v step is an
// inference (FAST_TRACK.md debts). Index 0 is -inf.
//
// MIT License
//
// Copyright (c) 2026 2SLABS, LLC
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
inline constexpr std::array<float, 128> kLiveVolumeDb{
    -std::numeric_limits<float>::infinity(),
    -67.05F,
    -64.53F,
    -62.40F,
    -60.61F,
    -59.15F,
    -57.67F,
    -56.23F,
    -54.84F,
    -53.48F,
    -52.12F,
    -50.77F,
    -49.46F,
    -48.20F,
    -46.96F,
    -45.71F,
    -44.50F,
    -43.32F,
    -42.17F,
    -41.05F,
    -39.93F,
    -38.85F,
    -37.79F,
    -36.77F,
    -35.76F,
    -34.77F,
    -33.81F,
    -32.88F,
    -31.98F,
    -31.10F,
    -30.23F,
    -29.40F,
    -28.59F,
    -27.81F,
    -27.05F,
    -26.31F,
    -25.61F,
    -24.92F,
    -24.26F,
    -23.63F,
    -23.01F,
    -22.43F,
    -21.87F,
    -21.33F,
    -20.82F,
    -20.34F,
    -19.87F,
    -19.44F,
    -19.02F,
    -18.64F,
    -18.27F,
    -17.94F,
    -17.62F,
    -17.31F,
    -16.99F,
    -16.68F,
    -16.36F,
    -16.05F,
    -15.73F,
    -15.42F,
    -15.10F,
    -14.79F,
    -14.47F,
    -14.16F,
    -13.84F,
    -13.53F,
    -13.21F,
    -12.90F,
    -12.58F,
    -12.27F,
    -11.95F,
    -11.64F,
    -11.32F,
    -11.01F,
    -10.69F,
    -10.38F,
    -10.06F,
    -9.75F,
    -9.43F,
    -9.12F,
    -8.80F,
    -8.49F,
    -8.17F,
    -7.86F,
    -7.54F,
    -7.23F,
    -6.91F,
    -6.60F,
    -6.28F,
    -5.97F,
    -5.65F,
    -5.34F,
    -5.02F,
    -4.71F,
    -4.39F,
    -4.08F,
    -3.76F,
    -3.45F,
    -3.13F,
    -2.82F,
    -2.50F,
    -2.19F,
    -1.87F,
    -1.56F,
    -1.24F,
    -0.93F,
    -0.61F,
    -0.30F,
    0.02F,
    0.33F,
    0.65F,
    0.96F,
    1.28F,
    1.59F,
    1.91F,
    2.22F,
    2.54F,
    2.85F,
    3.17F,
    3.48F,
    3.80F,
    4.11F,
    4.43F,
    4.74F,
    5.06F,
    5.37F,
    5.69F,
    6.00F,
};

}  // namespace ms::presentation
