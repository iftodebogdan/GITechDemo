# Generates textures/noise.dds, the 3D density map of the fog. It tiles along all three axes.
import math
import os
import random
import struct

SIZE = 64
SEED = 2015

# Noise cells along each side of the texture, and how much each octave adds.
# The texture only tiles if the cell counts divide its size.
OCTAVES = ((8, 1.0), (16, 0.5))

# Density between and averaged over the patches (0 - 255). The strength of the fog scales with the mean.
MINIMUM = 25.0
MEAN = 55.0

# Where a patch starts and how soft its edge is, in standard deviations of the noise.
# A higher threshold makes the patches fewer and denser.
THRESHOLD = 0.5
SOFTNESS = 0.9


def random_direction(rng):
    z = rng.random() * 2.0 - 1.0
    angle = rng.random() * 2.0 * math.pi
    r = math.sqrt(1.0 - z * z)
    return (r * math.cos(angle), r * math.sin(angle), z)


def lerp(a, b, t):
    return a + (b - a) * t


def add_perlin_noise(volume, cells, amplitude, rng):
    gradients = [random_direction(rng) for _ in range(cells ** 3)]
    step = SIZE // cells

    # The same for every axis: both surrounding cell corners, the distance to them and the blend weight
    axis = []
    for i in range(SIZE):
        cell = i // step
        t = (i % step + 0.5) / step
        axis.append((cell, (cell + 1) % cells, t, t * t * t * (t * (t * 6.0 - 15.0) + 10.0)))

    index = 0
    for z0, z1, tz, wz in axis:
        for y0, y1, ty, wy in axis:
            rows = [(gradients[(z * cells + y) * cells:(z * cells + y + 1) * cells], dy, dz)
                    for z, dz in ((z0, tz), (z1, tz - 1.0))
                    for y, dy in ((y0, ty), (y1, ty - 1.0))]
            for x0, x1, tx, wx in axis:
                n = []
                for row, dy, dz in rows:
                    a = row[x0]
                    b = row[x1]
                    yz_a = a[1] * dy + a[2] * dz
                    yz_b = b[1] * dy + b[2] * dz
                    n.append(lerp(a[0] * tx + yz_a, b[0] * (tx - 1.0) + yz_b, wx))
                volume[index] += amplitude * lerp(lerp(n[0], n[1], wy), lerp(n[2], n[3], wy), wz)
                index += 1


def patch_density(noise):
    t = min(1.0, max(0.0, (noise - THRESHOLD) / SOFTNESS * 0.5 + 0.5))
    return t * t * (3.0 - 2.0 * t)


def dds_header():
    # Caps, height, width, pixel format, mip count, linear size and depth are valid
    flags = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000 | 0x800000
    luminance = (32, 0x20000, 0, 8, 0xFF, 0xFF, 0xFF, 0)
    complex_texture, volume = 0x1008, 0x200000
    fields = (124, flags, SIZE, SIZE, SIZE, SIZE, 1) + (0,) * 11 + luminance + (complex_texture, volume, 0, 0, 0)
    return b"DDS " + struct.pack("<31I", *fields)


def main():
    rng = random.Random(SEED)
    volume = [0.0] * SIZE ** 3
    for cells, amplitude in OCTAVES:
        add_perlin_noise(volume, cells, amplitude, rng)

    mean = sum(volume) / len(volume)
    deviation = math.sqrt(sum((v - mean) ** 2 for v in volume) / len(volume))
    volume = [patch_density((v - mean) / deviation) for v in volume]
    scale = (MEAN - MINIMUM) * len(volume) / sum(volume)
    texels = bytearray(int(min(255.0, MINIMUM + v * scale) + 0.5) for v in volume)

    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures", "noise.dds")
    with open(path, "wb") as f:
        f.write(dds_header() + texels)


main()
